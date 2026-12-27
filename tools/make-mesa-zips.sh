#!/usr/bin/env bash
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The Mesa OpenGL that MicroRPG 7 downloads on Windows PCs with no GPU driver (src/game/mesa_win.cpp):
# opengl32.dll + libgallium_wgl.dll (llvmpipe, every processor core) from the official mesa-dist-win
# release-msvc build (static C runtime, nothing else to install), checked against the GitHub release digest.
# Writes update/mesa-VER-x64.zip and update/mesa-VER-x86.zip and prints their sha256 and size for mesa_win.cpp.
#   tools/make-mesa-zips.sh
set -euo pipefail
SRC="$(cd "$(dirname "$0")/.." && pwd)"
VER=26.3.2
SHA=c84f03ab5732298821e9d72c9d459f5301a1f1a98ce9a195f0e5fabfc8056d08 # mesa3d-26.3.2-release-msvc.7z
W="${MRPG7_BUILD:-/mnt/Samsung980Pro/ArchLinux/DESENVOLVIMENTO/microrpg7}/mesa-src"
mkdir -p "$W"
A="$W/mesa3d-$VER-release-msvc.7z"
[ -f "$A" ] || gh release download "$VER" --repo pal1000/mesa-dist-win -p "mesa3d-$VER-release-msvc.7z" -D "$W"
echo "$SHA  $A" | sha256sum -c -
rm -rf "$W/release-msvc" && mkdir -p "$W/release-msvc"
bsdtar -xf "$A" -C "$W/release-msvc"
for a in x64 x86; do
  python3 -I - "$SRC/update/mesa-$VER-$a.zip" "$W/release-msvc/$a" "$VER" <<'PY'
import sys, zipfile
out, d, ver = sys.argv[1], sys.argv[2], sys.argv[3]
note = ("Mesa 3D %s (https://mesa3d.org), Windows build by mesa-dist-win (https://github.com/pal1000/mesa-dist-win),\n"
        "release-msvc package, unchanged. MicroRPG loads it only on PCs whose graphics driver has no OpenGL.\n\n"
        "Mesa is free software under the MIT license:\n\n"
        "Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated\n"
        "documentation files (the \"Software\"), to deal in the Software without restriction, including without limitation\n"
        "the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to\n"
        "permit persons to whom the Software is furnished to do so, subject to the following conditions:\n\n"
        "The above copyright notice and this permission notice shall be included in all copies or substantial portions of\n"
        "the Software.\n\n"
        "THE SOFTWARE IS PROVIDED \"AS IS\", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO\n"
        "THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE\n"
        "AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,\n"
        "TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE\n"
        "SOFTWARE.\n") % ver
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for f in ("opengl32.dll", "libgallium_wgl.dll"):
        info = zipfile.ZipInfo(f, date_time=(2026, 12, 18, 0, 0, 0))
        info.compress_type = zipfile.ZIP_DEFLATED
        z.writestr(info, open(d + "/" + f, "rb").read(), compresslevel=9)
    info = zipfile.ZipInfo("MESA_LICENSE.txt", date_time=(2026, 12, 18, 0, 0, 0))
    info.compress_type = zipfile.ZIP_DEFLATED
    z.writestr(info, note)
PY
  echo "$a $(sha256sum "$SRC/update/mesa-$VER-$a.zip" | cut -d' ' -f1) $(stat -c %s "$SRC/update/mesa-$VER-$a.zip")"
done
