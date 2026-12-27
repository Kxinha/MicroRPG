#!/usr/bin/env bash
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build MicroRPG 7 distribution packages on the Samsung disk (VERSION defaults to CMakeLists.txt):
#   MicroRPG-VERSION-x86_64.AppImage
#   microrpg_VERSION-1_amd64.deb
#   microrpg-VERSION-1.x86_64.rpm
#   microrpg-VERSION-1-x86_64.pkg.tar.zst
#   MicroRPG-VERSION-linux-x86_64.zip
#   MicroRPG-VERSION-linux-x86_32.zip
#   MicroRPG-VERSION-windows-x86_64.zip
#   MicroRPG-VERSION-windows-x86_32.zip
#   SHA256SUMS
# The Linux binaries come from tools/build-linux.sh (AlmaLinux 8 box, glibc 2.28).
#   tools/package.sh [VERSION]
set -euo pipefail

SRC="$(cd "$(dirname "$0")/.." && pwd)"
CMAKE_VERSION="$(sed -n 's/^project(MicroRPG7 VERSION \([0-9.]*\).*/\1/p' "$SRC/CMakeLists.txt")"
VERSION="${1:-$CMAKE_VERSION}"
NET_VERSION="$(sed -n 's/.*MRPG_VERSION = "\([0-9.]*\)".*/\1/p' "$SRC/src/core/net.h")"
if [ "$VERSION" != "$CMAKE_VERSION" ] || [ "$VERSION" != "$NET_VERSION" ]; then
  echo "version $VERSION differs from CMakeLists.txt ($CMAKE_VERSION) or src/core/net.h ($NET_VERSION)" >&2; exit 1
fi
BASE="${MRPG7_BUILD:-/mnt/Samsung980Pro/ArchLinux/DESENVOLVIMENTO/microrpg7}"
DIST="$BASE/dist"
WORK="$BASE/pkgwork"
DEPS="$BASE/deps"
CACHE="${XDG_CACHE_HOME:-$HOME/.cache}/microrpg-build"
APP_ID="io.github.kxinha.MicroRPG"
GEN=""
command -v ninja >/dev/null && GEN="-G Ninja"

mkdir -p "$DIST" "$WORK"
rm -rf "$WORK"/*
rm -f "$DIST"/*

make_zip() {
  local out="$1" dir="$2"
  python3 - "$out" "$dir" <<'PY'
import os, sys, zipfile
out, root = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for cur, _, files in os.walk(root):
        for f in sorted(files):
            full = os.path.join(cur, f)
            rel = os.path.relpath(full, root)
            zf.write(full, rel)
PY
}

stage_linux_tree() {
  local d="$1" kind="$2"
  rm -rf "$d"
  install -Dm755 "$LIN64" "$d/usr/lib/microrpg/microrpg"
  cp -a "$SRC/assets" "$d/usr/lib/microrpg/assets"
  printf '%s\n' "$kind" > "$d/usr/lib/microrpg/install-kind"
  chmod 644 "$d/usr/lib/microrpg/install-kind"
  install -Dm755 "$SRC/packaging/microrpg-launcher.sh" "$d/usr/bin/microrpg"
  install -Dm644 "$SRC/packaging/$APP_ID.desktop" "$d/usr/share/applications/$APP_ID.desktop"
  install -Dm644 "$SRC/packaging/icon.svg" "$d/usr/share/icons/hicolor/scalable/apps/$APP_ID.svg"
  install -Dm644 "$WORK/icon-256.png" "$d/usr/share/icons/hicolor/256x256/apps/$APP_ID.png"
  install -Dm644 "$SRC/packaging/$APP_ID.metainfo.xml" "$d/usr/share/metainfo/$APP_ID.metainfo.xml"
  install -Dm644 "$SRC/LICENSE" "$d/usr/share/licenses/microrpg/LICENSE"
  install -Dm644 "$SRC/AUDIO_CREDITS.md" "$d/usr/share/doc/microrpg/AUDIO_CREDITS.md"
}

echo "==> [1/6] Linux x86_64 and x86_32 Release builds (AlmaLinux 8 box, glibc 2.28)"
"$SRC/tools/build-linux.sh"
LIN64="$WORK/microrpg-x86_64"; LIN32="$WORK/microrpg-x86_32"
install -m755 "$BASE/el8-x64/microrpg" "$LIN64"; strip -s "$LIN64"
install -m755 "$BASE/el8-x86/microrpg" "$LIN32"; strip -s "$LIN32"

rsvg-convert -w 256 -h 256 "$SRC/packaging/icon.svg" -o "$WORK/icon-256.png"

echo "==> [2/6] Portable Linux x86_64 zip"
mkdir -p "$WORK/lin64"
install -m755 "$LIN64" "$WORK/lin64/microrpg"
install -m755 "$SRC/packaging/microrpg-launcher.sh" "$WORK/lin64/MicroRPG.sh"
cp -a "$SRC/assets" "$WORK/lin64/assets"
cp "$SRC/LICENSE" "$WORK/lin64/LICENSE"
cp "$SRC/AUDIO_CREDITS.md" "$WORK/lin64/"
make_zip "$DIST/MicroRPG-$VERSION-linux-x86_64.zip" "$WORK/lin64"

echo "==> [3/6] .deb, .rpm, Arch .pkg.tar.zst"
stage_linux_tree "$WORK/deb" deb
mkdir -p "$WORK/deb/DEBIAN"
sed "s/@VERSION@/$VERSION/; s/@SIZE@/$(du -sk "$WORK/deb/usr" | cut -f1)/" "$SRC/packaging/deb-control" > "$WORK/deb/DEBIAN/control"
dpkg-deb --root-owner-group -Zxz --build "$WORK/deb" "$DIST/microrpg_${VERSION}-1_amd64.deb" >/dev/null

stage_linux_tree "$WORK/rpmsrc/root" rpm
rpmbuild -bb --quiet --define "_topdir $WORK/rpm" --define "_sourcedir $WORK/rpmsrc" \
  --define "mrpg_version $VERSION" --define "_build_id_links none" "$SRC/packaging/microrpg.spec" >/dev/null
cp "$WORK/rpm/RPMS/x86_64/microrpg-$VERSION-1.x86_64.rpm" "$DIST/"

mkdir -p "$WORK/arch"
stage_linux_tree "$WORK/arch/root" arch
sed "s/@VERSION@/$VERSION/" "$SRC/packaging/PKGBUILD" > "$WORK/arch/PKGBUILD"
(cd "$WORK/arch" && PKGDEST="$DIST" SRCDEST="$WORK/arch" BUILDDIR="$WORK/arch/b" PKGEXT=.pkg.tar.zst \
  PACKAGER="Kxinha <110578985+Kxinha@users.noreply.github.com>" makepkg -f --nodeps --noconfirm >/dev/null 2>&1)

echo "==> [4/6] AppImage"
if [ -s "$CACHE/runtime-x86_64" ]; then
  ad="$WORK/AppDir"
  mkdir -p "$ad/usr/bin"
  install -m755 "$LIN64" "$ad/usr/bin/microrpg"
  cp -a "$SRC/assets" "$ad/usr/bin/assets"
  install -m755 "$SRC/packaging/microrpg-launcher.sh" "$ad/AppRun"
  cp "$SRC/packaging/$APP_ID.desktop" "$ad/$APP_ID.desktop"
  cp "$WORK/icon-256.png" "$ad/$APP_ID.png"
  cp "$WORK/icon-256.png" "$ad/.DirIcon"
  install -Dm644 "$SRC/packaging/$APP_ID.metainfo.xml" "$ad/usr/share/metainfo/$APP_ID.appdata.xml"
  if command -v mksquashfs >/dev/null 2>&1; then
    mksquashfs "$ad" "$WORK/AppDir.squashfs" -root-owned -noappend -comp zstd -Xcompression-level 19 -quiet -no-progress >/dev/null
  elif command -v podman >/dev/null 2>&1; then
    podman run --rm -v "$WORK:/w:Z" docker.io/library/debian:13 sh -c \
      'export DEBIAN_FRONTEND=noninteractive; apt-get update -qq >/dev/null && apt-get install -y -qq --no-install-recommends squashfs-tools >/dev/null &&
       mksquashfs /w/AppDir /w/AppDir.squashfs -root-owned -noappend -comp zstd -Xcompression-level 19 -quiet -no-progress >/dev/null'
  fi
  if [ -s "$WORK/AppDir.squashfs" ]; then
    cat "$CACHE/runtime-x86_64" "$WORK/AppDir.squashfs" > "$DIST/MicroRPG-$VERSION-x86_64.AppImage"
    chmod 755 "$DIST/MicroRPG-$VERSION-x86_64.AppImage"
  fi
fi

echo "==> [5/6] Windows x86_64 and x86_32 (MinGW cross-compile)"
for arch in win64 win32; do
  if [ "$arch" = win64 ]; then
    tc="$SRC/packaging/toolchain-win64.cmake"; zipname="MicroRPG-$VERSION-windows-x86_64.zip"; strip_bin=x86_64-w64-mingw32-strip
  else
    tc="$SRC/packaging/toolchain-win32.cmake"; zipname="MicroRPG-$VERSION-windows-x86_32.zip"; strip_bin=i686-w64-mingw32-strip
  fi
  mkdir -p "$WORK/$arch"
  # MicroRPG.exe draws with OpenGL; MicroRPG-software.exe (Raylib's software renderer) is what it starts
  # by itself on a Windows with no GPU driver (Basic Display Adapter, virtual machines)
  for kind in gl soft; do
    if [ $kind = gl ]; then bdir="$BASE/$arch"; soft=OFF; out=MicroRPG.exe; else bdir="$BASE/$arch-soft"; soft=ON; out=MicroRPG-software.exe; fi
    # a folder made when the Raylib build folder was shared starts over (each build has its own now)
    if [ -f "$bdir/CMakeCache.txt" ] && grep -q "^raylib_BINARY_DIR:STATIC=$DEPS/" "$bdir/CMakeCache.txt"; then rm -rf "$bdir"; fi
    cmake -S "$SRC" -B "$bdir" $GEN -DCMAKE_BUILD_TYPE=Release -DMRPG_SANITIZE=OFF -DMRPG_SOFT=$soft -DMRPG_UPDATES=ON \
      -DCMAKE_TOOLCHAIN_FILE="$tc" -DFETCHCONTENT_SOURCE_DIR_RAYLIB="$DEPS/raylib-src" -DFETCHCONTENT_FULLY_DISCONNECTED=ON >/dev/null
    nice -n 10 cmake --build "$bdir" -j"$(nproc)" --target microrpg >"$bdir/pkg_build.log" 2>&1
    "$strip_bin" -s "$bdir/microrpg.exe" || true
    # refuse an exe that needs a DLL a clean Windows does not have (7.0.0 asked for libwinpthread-1.dll)
    extra="$(x86_64-w64-mingw32-objdump -p "$bdir/microrpg.exe" | awk '/DLL Name/ {print $3}' |
      grep -viE '^(kernel32|user32|gdi32|shell32|winmm|ws2_32|opengl32|advapi32|ole32|version|msvcrt|ntdll|shcore|api-ms-win-crt-[a-z0-9-]+)\.dll$' || true)"
    if [ -n "$extra" ]; then echo "$bdir/microrpg.exe needs DLLs Windows does not have: $extra" >&2; exit 1; fi
    # and a window program (subsystem 2), never a console one that opens a black window next to the game
    sub="$(x86_64-w64-mingw32-objdump -p "$bdir/microrpg.exe" | awk '/^Subsystem/ {s = $2} END {print s}')"
    if [ "$sub" != 00000002 ]; then echo "$bdir/microrpg.exe is a console program (subsystem $sub)" >&2; exit 1; fi
    cp "$bdir/microrpg.exe" "$WORK/$arch/$out"
  done
  cp -a "$SRC/assets" "$WORK/$arch/assets"
  sed 's/$/\r/' "$SRC/LICENSE" > "$WORK/$arch/LICENSE.txt"
  cp "$SRC/AUDIO_CREDITS.md" "$WORK/$arch/"
  make_zip "$DIST/$zipname" "$WORK/$arch"
done

echo "==> [6/6] Portable Linux x86_32 zip"
mkdir -p "$WORK/lin32"
install -m755 "$LIN32" "$WORK/lin32/microrpg"
install -m755 "$SRC/packaging/microrpg-launcher.sh" "$WORK/lin32/MicroRPG.sh"
cp -a "$SRC/assets" "$WORK/lin32/assets"
cp "$SRC/LICENSE" "$WORK/lin32/LICENSE"
cp "$SRC/AUDIO_CREDITS.md" "$WORK/lin32/"
make_zip "$DIST/MicroRPG-$VERSION-linux-x86_32.zip" "$WORK/lin32"

(cd "$DIST" && rm -f SHA256SUMS && sha256sum -- * > SHA256SUMS)
echo "==> Done! Packages in $DIST:"
ls -lh "$DIST"
