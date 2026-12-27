#!/usr/bin/env bash
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Runs the Linux files of dist/ on many distributions in podman, from the oldest the build box
# supports (glibc 2.28: Debian 10, AlmaLinux 8) to the newest. In each container, in its own Xvfb
# with Mesa's software OpenGL (never on the desktop):
#   1. the portable zip through MicroRPG.sh draws the title menu (--shot)
#   2. the distro's own package (deb, rpm, pacman) installs with its package manager, and
#      `microrpg` draws the menu and plays a floor with the bot
#   3. the AppImage (APPIMAGE_EXTRACT_AND_RUN, containers have no FUSE) draws the menu
#   4. with no OpenGL at all (Xvfb without GLX) the game says why, exits with code 3 and the
#      launcher tries once with software OpenGL
#   5. on the distros marked DL the real game downloads the music packs from GitHub (curl, or
#      wget on Ubuntu) and their sha256 is checked
# Ubuntu 18.04 (glibc 2.27) is older than the deb allows: only the zip is tried there.
# The 32-bit zip runs on i386 Debian 10.
#
#   tests/distros.sh [all | debian10 ubuntu24 ... ]   (logs and pictures in /tmp/mrpg7-distros)
set -uo pipefail
SRC="$(cd "$(dirname "$0")/.." && pwd)"
BASE="${MRPG7_BUILD:-/mnt/Samsung980Pro/ArchLinux/DESENVOLVIMENTO/microrpg7}"
DIST="$BASE/dist"
V="$(sed -n 's/^project(MicroRPG7 VERSION \([0-9.]*\).*/\1/p' "$SRC/CMakeLists.txt")"
command -v podman >/dev/null || { echo "podman is needed" >&2; exit 1; }
for f in "MicroRPG-$V-linux-x86_64.zip" "MicroRPG-$V-linux-x86_32.zip" "microrpg_${V}-1_amd64.deb" \
         "microrpg-$V-1.x86_64.rpm" "microrpg-$V-1-x86_64.pkg.tar.zst" "MicroRPG-$V-x86_64.AppImage"; do
    [ -s "$DIST/$f" ] || { echo "$DIST/$f missing, run tools/package.sh first" >&2; exit 1; }
done
ALL="debian10 debian11 debian12 debian13 ubuntu18 ubuntu20 ubuntu22 ubuntu24 ubuntu26 alma8 alma9 fedora43 fedora45 leap15 tumbleweed arch i386"
[ $# -eq 0 ] || [ "$1" = all ] && set -- $ALL
T=/tmp/mrpg7-distros
rm -rf "$T"; mkdir -p "$T/zip64" "$T/zip32" "$T/out"
(cd "$T/zip64" && python3 -m zipfile -e "$DIST/MicroRPG-$V-linux-x86_64.zip" .) || exit 1
(cd "$T/zip32" && python3 -m zipfile -e "$DIST/MicroRPG-$V-linux-x86_32.zip" .) || exit 1
chmod 755 "$T/zip64/microrpg" "$T/zip64/MicroRPG.sh" "$T/zip32/microrpg" "$T/zip32/MicroRPG.sh"

cat >"$T/inside.sh" <<'EOS'
#!/bin/sh
# Runs inside the container as root. FAMILY: deb rpm suse arch old i386
set -u
step() { printf '### %s\n' "$*"; }
q() { "$@" >/tmp/pm.log 2>&1 || { tail -n 15 /tmp/pm.log; return 1; }; }
GET=curl
[ "${DISTRO#ubuntu}" != "$DISTRO" ] && GET=wget # Ubuntu desktops come with wget, not curl
case "$FAMILY" in
  deb|old|i386)
    export DEBIAN_FRONTEND=noninteractive
    if [ "$DISTRO" = debian10 ] || [ "$DISTRO" = i386 ]; then # buster lives in the archive now
        echo "deb http://archive.debian.org/debian buster main" > /etc/apt/sources.list
        rm -f /etc/apt/sources.list.d/*
        echo 'Acquire::Check-Valid-Until "false";' > /etc/apt/apt.conf.d/99archive
    fi
    if [ "$DISTRO" = debian11 ]; then # bullseye's LTS ended in 2026, its security pool is gone
        rm -f /etc/apt/sources.list.d/debian.sources
        echo "deb http://deb.debian.org/debian bullseye main" > /etc/apt/sources.list
    fi
    q apt-get update && q apt-get install -y --no-install-recommends xvfb xauth libgl1-mesa-dri libgl1 libx11-6 libxext6 \
        libxcursor1 libxinerama1 libxrandr2 libxi6 ca-certificates $GET
    step "deps exit $?" ;;
  rpm)
    q dnf install -y xorg-x11-server-Xvfb mesa-dri-drivers mesa-libGL libX11 libXext libXcursor libXinerama libXrandr libXi findutils
    step "deps exit $?" ;;
  suse)
    q zypper -n --gpg-auto-import-keys in --no-recommends xorg-x11-server-Xvfb Mesa-dri Mesa-libGL1 libX11-6 libXext6 libXcursor1 libXinerama1 libXrandr2 libXi6
    step "deps exit $?" ;;
  arch)
    q pacman -Sy --noconfirm xorg-server-xvfb mesa libx11 libxext libxcursor libxinerama libxrandr libxi
    step "deps exit $?" ;;
esac
step "glibc $(ldd --version 2>&1 | head -n1)"
Xvfb :99 -screen 0 1280x720x24 -nolisten tcp >/tmp/xvfb.log 2>&1 &
Xvfb :98 -screen 0 1280x720x24 -nolisten tcp -extension GLX >/tmp/xvfb98.log 2>&1 &
for _ in $(seq 50); do [ -e /tmp/.X11-unix/X99 ] && [ -e /tmp/.X11-unix/X98 ] && break; sleep 0.2; done
export DISPLAY=:99 HOME=/tmp/home XDG_RUNTIME_DIR=/tmp
mkdir -p "$HOME"

shot() { # shot NAME COMMAND...: a picture of the game, its exit code and the GPU it drew with
    n="$1"; shift
    step "begin $n"
    XDG_DATA_HOME="/tmp/data-$n" timeout 120 "$@" --shot "/out/$DISTRO-$n.png" --size 1280x720 >"/tmp/shot-$n.log" 2>&1
    rc=$?
    grep -v "FONT:" "/tmp/shot-$n.log" | tail -n 4
    step "$n exit $rc"
}

if [ "$FAMILY" = i386 ]; then
    step "zip files $(ls /zip32 | tr '\n' ' ')"
    shot zip32 /zip32/MicroRPG.sh --screen menu --frames 30
    exit 0
fi

# 1. the portable zip (unpacked on the host, read only here)
step "zip files $(ls /zip64 | tr '\n' ' ')"
shot zip /zip64/MicroRPG.sh --screen menu --frames 30
[ "$FAMILY" = old ] && exit 0

# 2. the distro's package
case "$FAMILY" in
  deb)  q apt-get install -y --no-install-recommends "/dist/microrpg_${V}-1_amd64.deb" ;;
  rpm)  q dnf install -y "/dist/microrpg-$V-1.x86_64.rpm" ;;
  suse) q zypper -n in --allow-unsigned-rpm "/dist/microrpg-$V-1.x86_64.rpm" ;;
  arch) q pacman -U --noconfirm "/dist/microrpg-$V-1-x86_64.pkg.tar.zst" ;;
esac
step "package exit $?"
step "kind $(cat /usr/lib/microrpg/install-kind 2>/dev/null) credits $(ls /usr/share/doc/microrpg/ 2>/dev/null)"
shot pkg microrpg --screen menu --frames 30
shot play microrpg --seed 7 --floor 3 --class Mage --auto --frames 240

# 3. the AppImage
cp "/dist/MicroRPG-$V-x86_64.AppImage" /tmp/m.AppImage && chmod +x /tmp/m.AppImage
export APPIMAGE_EXTRACT_AND_RUN=1
shot appimage /tmp/m.AppImage --screen menu --frames 30
unset APPIMAGE_EXTRACT_AND_RUN

# 4. no OpenGL at all: a clear line, exit 3, one software try by the launcher
step "begin nogl"
DISPLAY=:98 XDG_DATA_HOME=/tmp/data-nogl timeout 60 microrpg --shot /tmp/nogl.png --screen menu >/tmp/nogl.log 2>&1
rc=$?
step "nogl retry $(grep -c "trying Mesa's software OpenGL" /tmp/nogl.log) message $(grep -c 'could not open its window' /tmp/nogl.log)"
step "nogl exit $rc"

# 5. the real music download from GitHub, by the real game (no --shot)
if [ "${DL:-0}" = 1 ]; then
    step "begin download with $GET"
    XDG_DATA_HOME=/tmp/dl timeout 400 microrpg >/tmp/dl.log 2>&1 &
    game=$!
    for _ in $(seq 360); do
        [ -s /tmp/dl/microrpg7/audio/audio-2.zip ] && [ -s /tmp/dl/microrpg7/audio/ambience-2.zip ] && break
        sleep 1
    done
    kill "$game" 2>/dev/null
    (cd /tmp/dl/microrpg7/audio 2>/dev/null && sha256sum *.zip)
    step "download done"
fi
EOS
chmod 755 "$T/inside.sh"

PASS=0; FAIL=0
ok()  { PASS=$((PASS + 1)); printf '\033[32m[PASS]\033[0m %s\n' "$*"; }
bad() { FAIL=$((FAIL + 1)); printf '\033[31m[FAIL]\033[0m %s\n' "$*"; }
has() { grep -qF -- "$1" "$2"; }
check_shot() { # check_shot LOG NAME WHAT: exit 0 and a picture with something on it
    local png="$T/out/$d-$2.png"
    if has "### $2 exit 0" "$1" && [ -s "$png" ] && python3 - "$png" <<'PY'
import sys, zlib, struct
# a picture with real content: PNG data that does not compress to almost nothing
data = open(sys.argv[1], "rb").read()
sys.exit(0 if len(data) > 20000 else 1)
PY
    then ok "$3 ($(du -k "$png" | cut -f1) KB picture)"
    else bad "$3"; sed -n "/^### begin $2\$/,/^### $2 exit/p" "$1" | tail -n 8 | sed 's/^/    /'; fi
}

run_one() {
    local d="$1" img fam dl=0
    case "$d" in
      debian10) img=docker.io/library/debian:10;  fam=deb ;;
      debian11) img=docker.io/library/debian:11;  fam=deb ;;
      debian12) img=docker.io/library/debian:12;  fam=deb ;;
      debian13) img=docker.io/library/debian:13;  fam=deb; dl=1 ;;
      ubuntu18) img=docker.io/library/ubuntu:18.04; fam=old ;;
      ubuntu20) img=docker.io/library/ubuntu:20.04; fam=deb ;;
      ubuntu22) img=docker.io/library/ubuntu:22.04; fam=deb ;;
      ubuntu24) img=docker.io/library/ubuntu:24.04; fam=deb; dl=1 ;;
      ubuntu26) img=docker.io/library/ubuntu:26.04; fam=deb ;;
      alma8)    img=docker.io/library/almalinux:8;  fam=rpm ;;
      alma9)    img=docker.io/library/almalinux:9;  fam=rpm ;;
      fedora43) img=registry.fedoraproject.org/fedora:43; fam=rpm ;;
      fedora45) img=registry.fedoraproject.org/fedora:45; fam=rpm ;;
      leap15)   img=registry.opensuse.org/opensuse/leap:15.6; fam=suse ;;
      tumbleweed) img=registry.opensuse.org/opensuse/tumbleweed:latest; fam=suse ;;
      arch)     img=docker.io/library/archlinux:latest; fam=arch ;;
      i386)     img=docker.io/i386/debian:10; fam=i386 ;;
      *) echo "unknown distro $d" >"$T/$d.log"; return ;;
    esac
    nice -n 10 podman run --rm -e DISTRO="$d" -e FAMILY="$fam" -e V="$V" -e DL="$dl" \
        -v "$DIST:/dist:ro" -v "$T/zip64:/zip64:ro" -v "$T/zip32:/zip32:ro" -v "$T/out:/out" \
        -v "$T/inside.sh:/inside.sh:ro" "$img" /inside.sh >"$T/$d.log" 2>&1
}

# four containers at a time
running=0
for d in "$@"; do
    run_one "$d" &
    running=$((running + 1))
    if [ "$running" -ge 4 ]; then wait -n; running=$((running - 1)); fi
done
wait

SHA_A="$(sed -n 's/.*{"audio-2.zip", "\([0-9a-f]*\)".*/\1/p' "$SRC/src/core/audio_pack.cpp")"
SHA_B="$(sed -n 's/.*{"ambience-2.zip", "\([0-9a-f]*\)".*/\1/p' "$SRC/src/core/audio_pack.cpp")"
for d in "$@"; do
    log="$T/$d.log"
    echo "== $d"
    if [ "$d" != ubuntu18 ] && [ "$d" != i386 ] && ! has "### deps exit 0" "$log"; then
        bad "$d: test tools did not install"; tail -n 15 "$log" | sed 's/^/    /'; continue
    fi
    case "$d" in
      i386)     check_shot "$log" zip32 "$d: 32-bit zip draws the menu ($(grep -o 'glibc .*' "$log" | head -n1 | cut -c1-40))"; continue ;;
      ubuntu18) check_shot "$log" zip "$d: zip draws the menu on glibc 2.27 (the deb asks for 2.28)"; continue ;;
    esac
    check_shot "$log" zip "$d: zip draws the menu ($(grep -o 'glibc .*' "$log" | head -n1 | cut -c1-40))"
    has "### package exit 0" "$log" && ok "$d: the package installs ($(grep -o 'kind .*' "$log" | head -n1))" \
        || { bad "$d: package install"; grep -B12 "### package exit" "$log" | sed 's/^/    /'; }
    check_shot "$log" pkg "$d: installed microrpg draws the menu"
    check_shot "$log" play "$d: installed microrpg plays floor 3 with the bot"
    check_shot "$log" appimage "$d: the AppImage draws the menu"
    if has "### nogl retry 1 message 2" "$log" && has "### nogl exit 3" "$log"; then ok "$d: no OpenGL gives the message, one software try, exit 3"
    else bad "$d: no OpenGL path"; sed -n '/^### begin nogl$/,/^### nogl exit/p' "$log" | sed 's/^/    /'; fi
    if has "### begin download" "$log"; then
        if has "$SHA_A  audio-2.zip" "$log" && has "$SHA_B  ambience-2.zip" "$log"; then
            ok "$d: the game downloaded both music packs from GitHub ($(grep -o 'download with [a-z]*' "$log"), sha256 right)"
        else bad "$d: music download"; sed -n '/^### begin download/,/^### download done/p' "$log" | sed 's/^/    /'; fi
    fi
done
echo
if [ "$FAIL" -eq 0 ]; then echo "distros: $PASS checks passed (logs and pictures in $T)"; else echo "distros: $FAIL failed, $PASS passed (logs and pictures in $T)"; exit 1; fi
