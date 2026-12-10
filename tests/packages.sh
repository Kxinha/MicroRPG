#!/usr/bin/env bash
# Installs the packages from dist/ in clean podman containers, checks that the
# game starts, then lets the in-game updater install a NEWER BUILD of the same
# package type from a local web server (MICRORPG_UPDATE_URL). pkexec is a shim
# that runs the command as root, so the real package manager does the work.
# The AppImage case runs on the host with a temporary XDG_DATA_HOME.
#
#   tests/packages.sh NEXT_ROOT [arch debian ubuntu fedora opensuse appimage]
#
# NEXT_ROOT is a copy of the repo where "tools/release.sh build X.Y.Z ...
# --new-build" made the newer build (its dist/ and update/ are served).
source "$(dirname "$0")/../tools/common.sh"
NEXT_ROOT="$(realpath "${1:?usage: tests/packages.sh NEXT_ROOT [distro...]}")"; shift
[ $# -gt 0 ] || set -- arch debian ubuntu fedora opensuse appimage
command -v podman >/dev/null || die "podman is needed"

BASE="$(python3 tools/manifest.py get release.version)"
BASE_BUILD="$(python3 tools/manifest.py get release.build)"
NEXT="$(cd "$NEXT_ROOT" && python3 tools/manifest.py get release.version)"
NEXT_BUILD="$(cd "$NEXT_ROOT" && python3 tools/manifest.py get release.build)"
[ "$NEXT_BUILD" -gt "$BASE_BUILD" ] || die "NEXT_ROOT must hold a newer build (made with --new-build)"
[ -f "dist/SHA256SUMS" ] || die "dist/ is empty, run tools/release.sh build first"

T=/tmp/microrpg-pkgtest
rm -rf "$T"; mkdir -p "$T/srv/releases"
ln -s "$NEXT_ROOT/update" "$T/srv/update"
ln -s "$NEXT_ROOT/dist" "$T/srv/releases/v$NEXT"
PORT="$(python3 -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1", 0)); print(s.getsockname()[1])')"
python3 -m http.server --bind 127.0.0.1 --directory "$T/srv" "$PORT" >"$T/http.log" 2>&1 &
HTTP=$!
trap 'kill $HTTP 2>/dev/null || true' EXIT
URL="http://127.0.0.1:$PORT/"

cat >"$T/inside.sh" <<'EOS'
#!/bin/sh
# Runs inside the container: install, start, update, start again.
set -u
step() { printf '### %s\n' "$*"; }
case "$DISTRO" in
  arch)     sed -i 's/^#\?DisableSandbox.*/DisableSandbox/' /etc/pacman.conf
            grep -q '^DisableSandbox' /etc/pacman.conf || sed -i '/^\[options\]/a DisableSandbox' /etc/pacman.conf
            pacman -Sy --noconfirm >/dev/null && pacman -U --noconfirm "/dist/$PKG" >/dev/null ;;
  debian|ubuntu) export DEBIAN_FRONTEND=noninteractive
            apt-get update -qq >/dev/null && apt-get install -y -qq "/dist/$PKG" >/dev/null ;;
  fedora)   dnf install -y -q "/dist/$PKG" >/dev/null ;;
  opensuse) zypper -q --non-interactive install --allow-unsigned-rpm "/dist/$PKG" >/dev/null ;;
esac
step "install exit $?"
printf '#!/bin/sh\nexec "$@"\n' >/usr/local/bin/pkexec; chmod 755 /usr/local/bin/pkexec
for f in /usr/bin/microrpg /usr/lib/microrpg/install-kind \
         /usr/share/applications/io.github.kxinha.MicroRPG.desktop \
         /usr/share/icons/hicolor/256x256/apps/io.github.kxinha.MicroRPG.png \
         /usr/share/metainfo/io.github.kxinha.MicroRPG.metainfo.xml; do
  [ -e "$f" ] && step "has $f" || step "MISSING $f"
done
step "kind $(cat /usr/lib/microrpg/install-kind 2>/dev/null)"
export XDG_DATA_HOME=/tmp/data MICRORPG_UPDATE_URL="$URL"
mkdir -p /tmp/data
( microrpg --headless -- --version 2>&1; echo "### version exit $?" ) | cat
( microrpg --headless -- --check-update 2>&1; echo "### check exit $?" ) | cat
( timeout 300 microrpg --headless -- --update 2>&1; echo "### update exit $?" ) | cat
( microrpg --headless -- --version 2>&1; echo "### version exit $?" ) | cat
EOS
chmod 755 "$T/inside.sh"

PASS=0; FAIL=0
ok()  { PASS=$((PASS + 1)); printf '\033[32m[PASS]\033[0m %s\n' "$*"; }
bad() { FAIL=$((FAIL + 1)); printf '\033[31m[FAIL]\033[0m %s\n' "$*"; }
expect() { # expect "text" file "description"
    if grep -qF -- "$1" "$2"; then ok "$3"; else bad "$3 (wanted: $1)"; tail -n 25 "$2" | sed 's/^/    /'; fi
}
check_log() { # check_log LOG NAME
    expect "MicroRPG $BASE (build $BASE_BUILD)" "$1" "$2: $BASE starts"
    expect "update: build $NEXT pending" "$1" "$2: finds build $NEXT"
    expect "update: installed, restarting" "$1" "$2: updater installed it"
    expect "update: up to date ($NEXT)" "$1" "$2: restarted into $NEXT"
    expect "MicroRPG $NEXT (build $NEXT_BUILD)" "$1" "$2: $NEXT starts after the update"
    if grep -q "OpenGL API" "$1"; then bad "$2: a window opened"; fi
}

for d in "$@"; do
    log="$T/$d.log"
    case "$d" in
      arch)     img=docker.io/library/archlinux:latest; pkg="microrpg-$BASE-1-x86_64.pkg.tar.zst" ;;
      debian)   img=docker.io/library/debian:13;        pkg="microrpg_${BASE}-1_amd64.deb" ;;
      ubuntu)   img=docker.io/library/ubuntu:24.04;     pkg="microrpg_${BASE}-1_amd64.deb" ;;
      fedora)   img=registry.fedoraproject.org/fedora:latest; pkg="microrpg-$BASE-1.x86_64.rpm" ;;
      opensuse) img=registry.opensuse.org/opensuse/tumbleweed:latest; pkg="microrpg-$BASE-1.x86_64.rpm" ;;
      appimage)
        msg "appimage (host, temporary data dir)"
        mkdir -p "$T/appimage/data"
        cp "dist/MicroRPG-$BASE-x86_64.AppImage" "$T/appimage/MicroRPG.AppImage"
        chmod 755 "$T/appimage/MicroRPG.AppImage"
        ai="$T/appimage/MicroRPG.AppImage"
        {
          ( XDG_DATA_HOME="$T/appimage/data" "$ai" --headless -- --version 2>&1; echo "### version exit $?" ) | cat
          ( MICRORPG_UPDATE_URL="$URL" XDG_DATA_HOME="$T/appimage/data" "$ai" --headless -- --check-update 2>&1; echo "### check exit $?" ) | cat
          ( MICRORPG_UPDATE_URL="$URL" XDG_DATA_HOME="$T/appimage/data" timeout 300 "$ai" --headless -- --update 2>&1; echo "### update exit $?" ) | cat
          ( XDG_DATA_HOME="$T/appimage/data" "$ai" --headless -- --version 2>&1; echo "### version exit $?" ) | cat
        } >"$log" 2>&1
        check_log "$log" appimage
        cmp -s "$ai" "$NEXT_ROOT/dist/MicroRPG-$NEXT-x86_64.AppImage" && ok "appimage: file on disk is the new AppImage" || bad "appimage: file on disk is not the new AppImage"
        ls "$T/appimage" | grep -qv '^\(MicroRPG.AppImage\|data\)$' && bad "appimage: leftovers $(ls "$T/appimage" | tr '\n' ' ')" || ok "appimage: no leftovers"
        continue ;;
      *) bad "unknown distro $d"; continue ;;
    esac
    msg "$d ($img, $pkg)"
    podman run --rm --network host -e DISTRO="$d" -e PKG="$pkg" -e URL="$URL" \
        -v "$ROOT/dist:/dist:ro" -v "$T/inside.sh:/inside.sh:ro" \
        "$img" /inside.sh >"$log" 2>&1 || true
    expect "### install exit 0" "$log" "$d: package installs"
    if grep -q "### MISSING" "$log"; then bad "$d: $(grep '### MISSING' "$log" | tr '\n' ' ')"; else ok "$d: launcher, desktop file, icon, metainfo"; fi
    check_log "$log" "$d"
done

echo
if [ "$FAIL" -eq 0 ]; then msg "packages: $PASS checks passed (logs in $T)"; else warn "packages: $FAIL failed, $PASS passed (logs in $T)"; exit 1; fi
