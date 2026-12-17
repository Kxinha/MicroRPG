#!/usr/bin/env bash
# Build MicroRPG 7.0 distribution packages on the Samsung disk:
#   MicroRPG-7.0.0-x86_64.AppImage
#   microrpg_7.0.0-1_amd64.deb
#   microrpg-7.0.0-1.x86_64.rpm
#   microrpg-7.0.0-1-x86_64.pkg.tar.zst
#   MicroRPG-7.0.0-linux-x86_64.zip
#   MicroRPG-7.0.0-windows-x86_64.zip
#   MicroRPG-7.0.0-windows-x86_32.zip
#   (and MicroRPG-7.0.0-linux-x86_32.zip when 32-bit X11/GL libs are available)
#   SHA256SUMS
set -euo pipefail

SRC="$(cd "$(dirname "$0")/.." && pwd)"
VERSION="${1:-7.0.0}"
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
  install -Dm755 "$BASE/release/microrpg" "$d/usr/lib/microrpg/microrpg"
  cp -a "$SRC/assets" "$d/usr/lib/microrpg/assets"
  printf '%s\n' "$kind" > "$d/usr/lib/microrpg/install-kind"
  chmod 644 "$d/usr/lib/microrpg/install-kind"
  install -Dm755 "$SRC/packaging/microrpg-launcher.sh" "$d/usr/bin/microrpg"
  install -Dm644 "$SRC/packaging/$APP_ID.desktop" "$d/usr/share/applications/$APP_ID.desktop"
  install -Dm644 "$SRC/packaging/icon.svg" "$d/usr/share/icons/hicolor/scalable/apps/$APP_ID.svg"
  install -Dm644 "$WORK/icon-256.png" "$d/usr/share/icons/hicolor/256x256/apps/$APP_ID.png"
  install -Dm644 "$SRC/packaging/$APP_ID.metainfo.xml" "$d/usr/share/metainfo/$APP_ID.metainfo.xml"
  install -Dm644 "$SRC/LICENSE" "$d/usr/share/licenses/microrpg/LICENSE"
}

echo "==> [1/6] Linux x86_64 Release build"
cmake -S "$SRC" -B "$BASE/release" $GEN -DCMAKE_BUILD_TYPE=Release -DMRPG_SANITIZE=OFF \
  -DFETCHCONTENT_BASE_DIR="$DEPS" -DFETCHCONTENT_UPDATES_DISCONNECTED=ON >/dev/null
nice -n 10 cmake --build "$BASE/release" -j"$(nproc)" --target microrpg >"$BASE/release/pkg_build.log" 2>&1
strip -s "$BASE/release/microrpg" || true

rsvg-convert -w 256 -h 256 "$SRC/packaging/icon.svg" -o "$WORK/icon-256.png"

echo "==> [2/6] Portable Linux x86_64 zip"
mkdir -p "$WORK/lin64"
install -m755 "$BASE/release/microrpg" "$WORK/lin64/microrpg"
install -m755 "$SRC/packaging/microrpg-launcher.sh" "$WORK/lin64/MicroRPG.sh"
cp -a "$SRC/assets" "$WORK/lin64/assets"
cp "$SRC/LICENSE" "$WORK/lin64/LICENSE"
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
  install -m755 "$BASE/release/microrpg" "$ad/usr/bin/microrpg"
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
  bdir="$BASE/$arch"
  cmake -S "$SRC" -B "$bdir" $GEN -DCMAKE_BUILD_TYPE=Release -DMRPG_SANITIZE=OFF \
    -DCMAKE_TOOLCHAIN_FILE="$tc" -DFETCHCONTENT_BASE_DIR="$DEPS" -DFETCHCONTENT_UPDATES_DISCONNECTED=ON >/dev/null
  nice -n 10 cmake --build "$bdir" -j"$(nproc)" --target microrpg >"$bdir/pkg_build.log" 2>&1
  "$strip_bin" -s "$bdir/microrpg.exe" || true
  mkdir -p "$WORK/$arch"
  cp "$bdir/microrpg.exe" "$WORK/$arch/MicroRPG.exe"
  cp -a "$SRC/assets" "$WORK/$arch/assets"
  sed 's/$/\r/' "$SRC/LICENSE" > "$WORK/$arch/LICENSE.txt"
  make_zip "$DIST/$zipname" "$WORK/$arch"
done

echo "==> [6/6] Linux x86_32 (optional if 32-bit X11/GL libs installed)"
if [ -f /usr/lib32/libGL.so ] && [ -f /usr/lib32/libX11.so ]; then
  bdir="$BASE/lin32"
  if cmake -S "$SRC" -B "$bdir" $GEN -DCMAKE_BUILD_TYPE=Release -DMRPG_SANITIZE=OFF \
      -DCMAKE_TOOLCHAIN_FILE="$SRC/packaging/toolchain-linux32.cmake" \
      -DFETCHCONTENT_BASE_DIR="$DEPS" -DFETCHCONTENT_UPDATES_DISCONNECTED=ON >/dev/null 2>&1 && \
     nice -n 10 cmake --build "$bdir" -j"$(nproc)" --target microrpg >"$bdir/pkg_build.log" 2>&1; then
    strip -s "$bdir/microrpg" || true
    mkdir -p "$WORK/lin32"
    install -m755 "$bdir/microrpg" "$WORK/lin32/microrpg"
    install -m755 "$SRC/packaging/microrpg-launcher.sh" "$WORK/lin32/MicroRPG.sh"
    cp -a "$SRC/assets" "$WORK/lin32/assets"
    cp "$SRC/LICENSE" "$WORK/lin32/LICENSE"
    make_zip "$DIST/MicroRPG-$VERSION-linux-x86_32.zip" "$WORK/lin32"
  else
    echo "  (skipped Linux x86_32: missing 32-bit X11/OpenGL dev libs)"
  fi
else
  echo "  (skipped Linux x86_32: /usr/lib32/libGL.so or libX11.so not found)"
fi

(cd "$DIST" && rm -f SHA256SUMS && sha256sum -- * > SHA256SUMS)
echo "==> Done! Packages in $DIST:"
ls -lh "$DIST"
