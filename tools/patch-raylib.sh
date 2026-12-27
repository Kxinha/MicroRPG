#!/bin/sh
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# MicroRPG's changes to Raylib 6.2, only for MicroRPG-software.exe (CMake applies them with MRPG_SOFT):
#   packaging/raylib-6.2-win32-input.patch  Raylib's Win32 backend (the only one with the software renderer on
#     Windows) fills no key queue and no character queue: GetKeyPressed and GetCharPressed stayed empty, so
#     names and addresses could not be typed. Adds both, like the GLFW backend does.
#   packaging/raylib-6.2-rlsw-speed.patch   the software renderer (rlsw) reads RGBA8 and font texels inline,
#     reads one texel where bilinear would land on texel centers anyway, skips fully clear texels, writes
#     opaque ones straight and inlines the usual alpha blend (about 30% more frames, same picture).
# Each patch is applied once; running it again changes nothing.
#   tools/patch-raylib.sh RAYLIB_SOURCE_DIR
set -eu
SRC="$(cd "$(dirname "$0")/.." && pwd)"
RL="$1"
cd "$RL"
for PATCH in "$SRC"/packaging/raylib-6.2-*.patch; do
  if git apply --reverse --check "$PATCH" 2>/dev/null; then continue; fi
  git apply "$PATCH"
  echo "patched $RL with $(basename "$PATCH")"
done
