#!/usr/bin/env bash
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# MicroRPG installer for Linux, https://github.com/Kxinha/MicroRPG
#
#   curl -fsSL https://raw.githubusercontent.com/Kxinha/MicroRPG/main/install.sh | bash
#
# It installs the package for this distro (.pkg.tar.zst with pacman, .deb with
# apt, .rpm with dnf or zypper) after checking its sha256 against the release's
# SHA256SUMS. Root is asked for once, with sudo in a terminal and pkexec
# otherwise. Distros without those package managers (and Fedora Atomic) get the
# AppImage for the user. Run it again later to update to a newer release.
#
# Arguments go after "bash -s --":
#   ... | bash -s -- --user         AppImage for this user only, no root
#   ... | bash -s -- --uninstall    remove MicroRPG (package or AppImage), saves stay
#
# Options go on the bash side of the pipe, for example "| MICRORPG_MIRROR=gitlab bash":
#   MICRORPG_MIRROR=gitlab      download from GitLab instead of GitHub
#   MICRORPG_VERSION=4.1.0      that release instead of the latest one
#   MICRORPG_FORMAT=deb         force the type (arch, deb, rpm or appimage)
#   MICRORPG_RELEASE_URL=...    any other folder with the release files (also file://)
set -euo pipefail

GITHUB="https://github.com/Kxinha/MicroRPG"
GITLAB="https://gitlab.com/kxinha/MicroRPG"
APP_ID="io.github.kxinha.MicroRPG"

msg()  { printf '\033[1;32m==>\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33m!!\033[0m %s\n' "$*" >&2; }
die()  { printf '\033[1;31mxx\033[0m %s\n' "$*" >&2; exit 1; }

# where the AppImage install puts things (all inside the user's home)
DATA_HOME="${XDG_DATA_HOME:-$HOME/.local/share}"
AI_DIR="$DATA_HOME/microrpg-appimage"
AI_FILE="$AI_DIR/MicroRPG.AppImage"
AI_BIN="$HOME/.local/bin/microrpg"
AI_DESKTOP="$DATA_HOME/applications/$APP_ID.desktop"
AI_ICON="$DATA_HOME/icons/hicolor/256x256/apps/$APP_ID.png"
AI_MARK="# installed by the MicroRPG installer (AppImage)"
mode=install

release_url() {
    local version="${MICRORPG_VERSION:-latest}" mirror="${MICRORPG_MIRROR:-github}"
    version="${version#v}"
    if [ -n "${MICRORPG_RELEASE_URL:-}" ]; then
        printf '%s\n' "${MICRORPG_RELEASE_URL%/}"
        return
    fi
    case "$mirror:$version" in
        gitlab:latest) echo "$GITLAB/-/releases/permalink/latest/downloads" ;;
        gitlab:*)      echo "$GITLAB/-/releases/v$version/downloads" ;;
        github:latest) echo "$GITHUB/releases/latest/download" ;;
        github:*)      echo "$GITHUB/releases/download/v$version" ;;
        *)             die "MICRORPG_MIRROR must be github or gitlab" ;;
    esac
}

is_ostree() { command -v rpm-ostree >/dev/null && [ -e /run/ostree-booted ]; }

# The package manager decides, not the distro name. pacman comes first because
# Arch can have dpkg and rpm installed as tools. Atomic Fedora gets the AppImage:
# rpm-ostree needs a reboot per update, the AppImage updates in place.
detect_format() {
    if [ -n "${MICRORPG_FORMAT:-}" ]; then
        case "$MICRORPG_FORMAT" in
            arch|pacman) echo arch ;;
            deb|rpm|appimage) echo "$MICRORPG_FORMAT" ;;
            *) die "MICRORPG_FORMAT must be arch, deb, rpm or appimage" ;;
        esac
        return
    fi
    if command -v pacman >/dev/null; then echo arch
    elif command -v apt-get >/dev/null && command -v dpkg >/dev/null; then echo deb
    elif is_ostree; then echo appimage
    elif command -v dnf >/dev/null || command -v zypper >/dev/null; then echo rpm
    else echo appimage
    fi
}

package_pattern() {
    case "$1" in
        arch)     echo 'microrpg-[0-9][0-9.]*-[0-9]+-x86_64\.pkg\.tar\.zst' ;;
        deb)      echo 'microrpg_[0-9][0-9.]*-[0-9]+_amd64\.deb' ;;
        rpm)      echo 'microrpg-[0-9][0-9.]*-[0-9]+\.x86_64\.rpm' ;;
        appimage) echo 'MicroRPG-[0-9][0-9.]*-x86_64\.AppImage' ;;
    esac
}

# root for one command: already root, sudo when there is a terminal to type the
# password in (or sudo needs none), pkexec otherwise (a desktop dialog)
as_root() {
    if [ "$(id -u)" -eq 0 ]; then
        "$@"
    elif command -v sudo >/dev/null && { sudo -n true 2>/dev/null || ( : </dev/tty ) 2>/dev/null; }; then
        sudo "$@"
    elif command -v pkexec >/dev/null; then
        pkexec "$@"
    else
        die "this needs root: run it as root, install sudo, or use the AppImage with: bash -s -- --user"
    fi
}

install_package() {
    local format="$1" file="$2"
    case "$format" in
        arch) as_root pacman -U --noconfirm --needed "$file" ;;
        # apt resolves the dependencies; the path has a slash so it is read as a file
        deb)  as_root apt-get install -y "$file" ;;
        rpm)
            if command -v dnf >/dev/null; then
                as_root dnf install -y "$file"
            else
                as_root zypper --non-interactive install --allow-unsigned-rpm "$file"
            fi ;;
    esac
}

refresh_menus() {
    command -v update-desktop-database >/dev/null && update-desktop-database -q "$DATA_HOME/applications" 2>/dev/null || true
    command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -q -t "$DATA_HOME/icons/hicolor" 2>/dev/null || true
    command -v kbuildsycoca6 >/dev/null && kbuildsycoca6 >/dev/null 2>&1 || true
}

install_appimage() {
    local file="$1"
    [ "$(id -u)" -ne 0 ] || warn "installing the AppImage for root only; run it as your normal user to get it in your menu"
    mkdir -p "$AI_DIR" "$(dirname "$AI_BIN")" "$(dirname "$AI_DESKTOP")" "$(dirname "$AI_ICON")"
    install -m755 "$file" "$AI_FILE.new" && mv -f "$AI_FILE.new" "$AI_FILE"
    # the icon comes out of the AppImage itself, nothing else is downloaded
    ( cd "$tmp" && APPIMAGE_EXTRACT_AND_RUN= "$AI_FILE" --appimage-extract "$APP_ID.png" >/dev/null 2>&1 ) || true
    [ -f "$tmp/squashfs-root/$APP_ID.png" ] && install -m644 "$tmp/squashfs-root/$APP_ID.png" "$AI_ICON"
    # a small launcher: without FUSE the AppImage is unpacked to /tmp and run from there
    rm -f "$AI_BIN"
    cat > "$AI_BIN" <<LAUNCHER
#!/bin/sh
$AI_MARK
if ! command -v fusermount3 >/dev/null 2>&1 && ! command -v fusermount >/dev/null 2>&1; then
    export APPIMAGE_EXTRACT_AND_RUN=1
fi
exec "$AI_FILE" "\$@"
LAUNCHER
    chmod 755 "$AI_BIN"
    cat > "$AI_DESKTOP" <<DESKTOP
[Desktop Entry]
Type=Application
Name=MicroRPG
GenericName=Dungeon action RPG
Comment=Endless procedural dungeon action RPG with co-op for up to 6 players
Exec="$AI_BIN"
Icon=$APP_ID
Terminal=false
Categories=Game;RolePlaying;ActionGame;
Keywords=rpg;roguelite;dungeon;coop;multiplayer;
StartupWMClass=MicroRPG
X-MicroRPG-AppImage=true
DESKTOP
    refresh_menus
    case ":$PATH:" in *":$HOME/.local/bin:"*) ;; *) warn "$HOME/.local/bin is not in your PATH, open MicroRPG from the menu or run $AI_BIN" ;; esac
}

package_installed() {
    if command -v pacman >/dev/null; then pacman -Q microrpg >/dev/null 2>&1 && echo arch && return; fi
    if command -v dpkg-query >/dev/null; then
        [ "$(dpkg-query -W -f '${Status}' microrpg 2>/dev/null || true)" = "install ok installed" ] && echo deb && return
    fi
    if command -v rpm >/dev/null; then rpm -q microrpg >/dev/null 2>&1 && echo rpm && return; fi
    return 0
}

uninstall() {
    local did=0 pkg
    if [ -f "$AI_BIN" ] && grep -qF "$AI_MARK" "$AI_BIN"; then
        rm -f "$AI_BIN" "$AI_FILE" "$AI_DESKTOP" "$AI_ICON"
        rmdir "$AI_DIR" 2>/dev/null || true
        refresh_menus
        msg "AppImage removed"; did=1
    fi
    pkg=$(package_installed)
    case "$pkg" in
        arch) as_root pacman -R --noconfirm microrpg; did=1 ;;
        deb)  as_root apt-get remove -y microrpg; did=1 ;;
        rpm)
            if command -v dnf >/dev/null; then as_root dnf remove -y microrpg
            else as_root zypper --non-interactive remove microrpg
            fi; did=1 ;;
    esac
    if [ "$did" = 1 ]; then
        msg "MicroRPG removed. Saves stay in $DATA_HOME/godot/app_userdata/MicroRPG"
    else
        msg "MicroRPG is not installed"
    fi
}

main() {
    for a in "$@"; do
        case "$a" in
            --user|--appimage) MICRORPG_FORMAT=appimage ;;
            --uninstall|--remove) mode=uninstall ;;
            *) die "unknown option $a (use --user or --uninstall)" ;;
        esac
    done
    [ "$(uname -s)" = Linux ] || die "this installer is for Linux; Windows: download the zip from $GITHUB/releases"
    if [ "$mode" = uninstall ]; then uninstall; return; fi
    [ "$(uname -m)" = x86_64 ] || die "the release files are for x86_64; on $(uname -m) run the game from source: $GITHUB#run-from-source"
    command -v curl >/dev/null || die "curl not found"
    command -v sha256sum >/dev/null || die "sha256sum not found (coreutils)"

    local format url pattern name
    format=$(detect_format)
    url=$(release_url)
    pattern=$(package_pattern "$format")
    # global, the EXIT trap runs after main has returned
    tmp=$(mktemp -d)
    trap 'rm -rf "${tmp:-}"' EXIT
    # apt reads local packages as its _apt user, so the folder must be readable
    chmod 755 "$tmp"

    msg "release files from $url"
    curl -fsSL "$url/SHA256SUMS" -o "$tmp/SHA256SUMS" || die "could not download SHA256SUMS from $url"
    name=$(grep -oE "  $pattern\$" "$tmp/SHA256SUMS" | sed 's/^  //' | head -n1 || true)
    [ -n "$name" ] || die "the release has no $format file"
    msg "downloading $name"
    curl -fL --progress-bar "$url/$name" -o "$tmp/$name" || die "could not download $name"
    chmod 644 "$tmp/$name"
    # only this file's line (plain shell, minimal systems may lack awk)
    ( cd "$tmp" && while read -r sum file; do if [ "$file" = "$name" ]; then printf '%s  %s\n' "$sum" "$file"; fi; done < SHA256SUMS \
        | sha256sum --quiet -c - ) \
        || die "sha256 does not match SHA256SUMS, nothing was installed"
    msg "sha256 checked"

    if [ "$format" = appimage ]; then
        install_appimage "$tmp/$name"
        msg "MicroRPG installed for $(id -un). Open it from the menu or run: microrpg"
        msg "Run the installer again to update. To remove it: curl -fsSL https://raw.githubusercontent.com/Kxinha/MicroRPG/main/install.sh | bash -s -- --uninstall"
        return
    fi

    msg "installing with the package manager (asks for root once)"
    install_package "$format" "$tmp/$name"
    if [ -x "$AI_BIN" ] && [ "$(id -u)" -ne 0 ] && grep -qF "$AI_MARK" "$AI_BIN" 2>/dev/null; then
        warn "$AI_BIN is the AppImage copy and comes first in your PATH; remove it with --uninstall first to use the package"
    fi
    msg "MicroRPG installed. Open it from the menu or run: microrpg. Run the installer again to update."
}

main "$@"
