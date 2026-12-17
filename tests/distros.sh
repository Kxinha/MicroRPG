#!/usr/bin/env bash
# Runs the Linux files of dist/ on many distributions in podman, from the oldest ones Godot 4.7
# supports (glibc 2.28: Debian 10, AlmaLinux / RHEL 8) to the newest. In each container:
#   1. the portable zip through MicroRPG.sh, in a virtual screen (Xvfb) with Mesa's software
#      OpenGL, plays the quick benchmark: real drawing on that distro's Mesa and glibc
#   2. the distro's own package (deb, rpm, pacman) installs with its package manager and
#      `microrpg` plays the benchmark too
#   3. the AppImage (--appimage-extract-and-run, containers have no FUSE) prints its version
#   4. the game asks GitHub and GitLab for updates over HTTPS, first with the distro's
#      certificates and on Debian / Ubuntu also before ca-certificates is installed
# Ubuntu 18.04 (glibc 2.27) only checks that a too old system gets a clear error.
#
#   tests/distros.sh [all | debian10 debian11 ... ]     (logs in /tmp/microrpg-distros)
source "$(dirname "$0")/../tools/common.sh"
command -v podman >/dev/null || die "podman is needed"
V="$(python3 tools/manifest.py get release.version)"
B="$(python3 tools/manifest.py get release.build)"
for f in "MicroRPG-$V-linux-x86_64.zip" "microrpg_${V}-1_amd64.deb" "microrpg-$V-1.x86_64.rpm" "microrpg-$V-1-x86_64.pkg.tar.zst" "MicroRPG-$V-x86_64.AppImage"; do
    [ -s "dist/$f" ] || die "dist/$f missing, run tools/release.sh build first"
done
ALL="debian10 debian11 debian12 debian13 ubuntu18 ubuntu20 ubuntu22 ubuntu24 ubuntu26 alma8 alma9 fedora43 fedora45 leap15 tumbleweed arch"
[ $# -eq 0 ] || [ "$1" = all ] && set -- $ALL
T=/tmp/microrpg-distros
rm -rf "$T/zip"; mkdir -p "$T/zip"
(cd "$T/zip" && unzip -q "$ROOT/dist/MicroRPG-$V-linux-x86_64.zip") || die "could not unzip the Linux zip"

cat >"$T/inside.sh" <<'EOS'
#!/bin/sh
# Runs inside the container as root. FAMILY: deb rpm suse arch old
set -u
step() { printf '### %s\n' "$*"; }
q() { "$@" >/tmp/pm.log 2>&1 || { tail -n 15 /tmp/pm.log; return 1; }; }
if [ "$FAMILY" = old ]; then # only the error of a too old system
    step "glibc $(ldd --version | head -n1)"
    /zip/MicroRPG.x86_64 --headless -- --version 2>&1 | head -n 3
    step "old exit $?"
    exit 0
fi
case "$FAMILY" in
  deb)
    export DEBIAN_FRONTEND=noninteractive
    if [ "$DISTRO" = debian10 ]; then # buster lives in the archive now
        echo "deb http://archive.debian.org/debian buster main" > /etc/apt/sources.list
        echo 'Acquire::Check-Valid-Until "false";' > /etc/apt/apt.conf.d/99archive
    fi
    if [ "$DISTRO" = debian11 ]; then # bullseye's LTS ended in 2026, its security pool is gone from the mirrors
        rm -f /etc/apt/sources.list.d/debian.sources
        echo "deb http://deb.debian.org/debian bullseye main" > /etc/apt/sources.list
    fi
    q apt-get update && q apt-get install -y --no-install-recommends xvfb xauth libgl1-mesa-dri libxcursor1 libxinerama1 libxrandr2 libxi6 libfontconfig1 fonts-dejavu-core
    step "deps exit $?"
    step "certificates $(ls /etc/ssl/certs/ca-certificates.crt 2>/dev/null || echo none)" ;;
  rpm)
    q dnf install -y xorg-x11-server-Xvfb mesa-dri-drivers mesa-libGL libXcursor libXinerama libXrandr libXi fontconfig findutils
    step "deps exit $?" ;;
  suse)
    q zypper -n --gpg-auto-import-keys in --no-recommends xorg-x11-server-Xvfb Mesa-dri Mesa-libGL1 libXcursor1 libXinerama1 libXrandr2 libXi6 fontconfig findutils
    step "deps exit $?" ;;
  arch)
    q pacman -Sy --noconfirm xorg-server-xvfb mesa libxcursor libxinerama libxrandr libxi fontconfig
    step "deps exit $?" ;;
esac
step "glibc $(ldd --version | head -n1)"
Xvfb :99 -screen 0 1280x800x24 -nolisten tcp >/tmp/xvfb.log 2>&1 &
for _ in $(seq 50); do [ -e /tmp/.X11-unix/X99 ] && break; sleep 0.2; done
export DISPLAY=:99 HOME=/tmp/home
mkdir -p "$HOME"

bench() { # bench NAME COMMAND...: the quick benchmark in its own data folder
    n="$1"; shift
    step "begin $n"
    XDG_DATA_HOME="/tmp/data-$n" XDG_STATE_HOME="/tmp/state-$n" timeout 300 "$@" --audio-driver Dummy -- --bench --bench-quick --bench-quit 2>&1 \
        | grep -E "OpenGL API|MicroRPG v|Floor 7|Floor 45|Floor 33|The Void|SCRIPT ERROR|Could not|software renderer|GLIBC|error while loading"
    step "$n exit $?"
}

# 1. the portable zip (unpacked on the host, read only here)
step "zip files $(ls /zip | tr '\n' ' ')"
bench zip /zip/MicroRPG.sh

# 4a. HTTPS before ca-certificates (Debian and Ubuntu images come without it)
if [ "$FAMILY" = deb ] && [ ! -e /etc/ssl/certs/ca-certificates.crt ]; then
    XDG_DATA_HOME=/tmp/data-tls0 timeout 120 /zip/MicroRPG.x86_64 --headless -- --check-update 2>&1 | grep -E "^update:|TLS|handshake" | head -n 5
    step "tls-nocerts exit $?"
fi

# 2. the distro's package
case "$FAMILY" in
  deb)  q apt-get install -y --no-install-recommends "/dist/microrpg_${V}-1_amd64.deb" ;;
  rpm)  q dnf install -y "/dist/microrpg-$V-1.x86_64.rpm" ;;
  suse) q zypper -n in --allow-unsigned-rpm "/dist/microrpg-$V-1.x86_64.rpm" ;;
  arch) q pacman -U --noconfirm "/dist/microrpg-$V-1-x86_64.pkg.tar.zst" ;;
esac
step "package exit $?"
step "kind $(cat /usr/lib/microrpg/install-kind 2>/dev/null)"
bench pkg microrpg

# 4b. HTTPS with the distro's certificates
[ "$FAMILY" = deb ] && q apt-get install -y --no-install-recommends ca-certificates
XDG_DATA_HOME=/tmp/data-tls timeout 120 microrpg --headless -- --check-update 2>&1 | grep -E "^update:|TLS|handshake" | head -n 5
step "tls exit $?"

# 3. the AppImage
cp "/dist/MicroRPG-$V-x86_64.AppImage" /tmp/m.AppImage && chmod +x /tmp/m.AppImage
XDG_DATA_HOME=/tmp/data-ai APPIMAGE_EXTRACT_AND_RUN=1 timeout 300 /tmp/m.AppImage --headless -- --version 2>&1 | tail -n 1
step "appimage exit $?"
EOS
chmod 755 "$T/inside.sh"

PASS=0; FAIL=0
ok()  { PASS=$((PASS + 1)); printf '\033[32m[PASS]\033[0m %s\n' "$*"; }
bad() { FAIL=$((FAIL + 1)); printf '\033[31m[FAIL]\033[0m %s\n' "$*"; }
has() { grep -qF -- "$1" "$2"; }
count() { grep -cE -- "$1" "$2" || true; }
check_bench() { # check_bench LOG NAME WHAT
    local blk
    blk="$(sed -n "/^### begin $2\$/,/^### $2 exit/p" "$1")"
    if printf '%s\n' "$blk" | grep -q "^### $2 exit 0" && [ "$(printf '%s\n' "$blk" | grep -cE 'Floor 7|Floor 45|Floor 33|The Void')" -ge 4 ] \
        && ! printf '%s\n' "$blk" | grep -q "SCRIPT ERROR"; then
        ok "$3: plays the benchmark ($(printf '%s\n' "$blk" | grep -o 'OpenGL API .* - Compatibility' | head -n1 | cut -c12-70))"
    else
        bad "$3: benchmark"; printf '%s\n' "$blk" | tail -n 12 | sed 's/^/    /'
    fi
}

for d in "$@"; do
    case "$d" in
      debian10) img=docker.io/library/debian:10;  fam=deb ;;
      debian11) img=docker.io/library/debian:11;  fam=deb ;;
      debian12) img=docker.io/library/debian:12;  fam=deb ;;
      debian13) img=docker.io/library/debian:13;  fam=deb ;;
      ubuntu18) img=docker.io/library/ubuntu:18.04; fam=old ;;
      ubuntu20) img=docker.io/library/ubuntu:20.04; fam=deb ;;
      ubuntu22) img=docker.io/library/ubuntu:22.04; fam=deb ;;
      ubuntu24) img=docker.io/library/ubuntu:24.04; fam=deb ;;
      ubuntu26) img=docker.io/library/ubuntu:26.04; fam=deb ;;
      alma8)    img=docker.io/library/almalinux:8;  fam=rpm ;;
      alma9)    img=docker.io/library/almalinux:9;  fam=rpm ;;
      fedora43) img=registry.fedoraproject.org/fedora:43; fam=rpm ;;
      fedora45) img=registry.fedoraproject.org/fedora:45; fam=rpm ;;
      leap15)   img=registry.opensuse.org/opensuse/leap:15.6; fam=suse ;;
      tumbleweed) img=registry.opensuse.org/opensuse/tumbleweed:latest; fam=suse ;;
      arch)     img=docker.io/library/archlinux:latest; fam=arch ;;
      *) bad "unknown distro $d"; continue ;;
    esac
    log="$T/$d.log"
    msg "$d ($img)"
    podman run --rm -e DISTRO="$d" -e FAMILY="$fam" -e V="$V" \
        -v "$ROOT/dist:/dist:ro" -v "$T/zip:/zip:ro" -v "$T/inside.sh:/inside.sh:ro" "$img" /inside.sh >"$log" 2>&1 || true
    if [ "$fam" = old ]; then
        if has "GLIBC_2.28' not found" "$log" || has 'GLIBC_2.2' "$log"; then ok "$d: a too old system gets a clear glibc error ($(grep -o 'GLIBC_2\.[0-9]*' "$log" | sort -V | tail -n1) wanted)"
        else bad "$d: no clear error"; tail -n 8 "$log" | sed 's/^/    /'; fi
        continue
    fi
    has "### deps exit 0" "$log" && ok "$d: $(grep -o 'glibc .*' "$log" | head -n1 | cut -c1-50)" || { bad "$d: test tools did not install"; tail -n 15 "$log" | sed 's/^/    /'; continue; }
    check_bench "$log" zip "$d zip"
    has "### package exit 0" "$log" && ok "$d: the package installs ($(grep -o 'kind .*' "$log" | head -n1))" || { bad "$d: package install"; grep -B12 "### package exit" "$log" | sed 's/^/    /'; }
    check_bench "$log" pkg "$d package"
    if has "### tls-nocerts" "$log"; then
        grep -A0 -B5 "### tls-nocerts" "$log" | grep -q "^update: up to date\|^update: .* pending" && ok "$d: HTTPS works without ca-certificates" \
            || { bad "$d: HTTPS without ca-certificates"; grep -B5 "### tls-nocerts" "$log" | sed 's/^/    /'; }
    fi
    grep -B5 "### tls exit" "$log" | grep -q "^update: up to date\|^update: .* pending" && ok "$d: HTTPS update check" \
        || { bad "$d: HTTPS update check"; grep -B5 "### tls exit" "$log" | sed 's/^/    /'; }
    grep -B2 "### appimage exit 0" "$log" | grep -qF "MicroRPG $V (build $B)" && ok "$d: the AppImage starts" \
        || { bad "$d: AppImage"; grep -B4 "### appimage exit" "$log" | sed 's/^/    /'; }
done

echo
if [ "$FAIL" -eq 0 ]; then msg "distros: $PASS checks passed (logs in $T)"; else warn "distros: $FAIL failed, $PASS passed (logs in $T)"; exit 1; fi
