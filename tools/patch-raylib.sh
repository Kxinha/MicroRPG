#!/bin/sh
# Raylib 6.2's Win32 backend (the only one with the software renderer on Windows, used by
# MicroRPG-software.exe) fills no key queue and no character queue: GetKeyPressed and GetCharPressed
# stay empty, so names and addresses could not be typed. packaging/raylib-6.2-win32-input.patch adds
# both, like the GLFW backend does. Applied once; running it again changes nothing.
#   tools/patch-raylib.sh RAYLIB_SOURCE_DIR
set -eu
SRC="$(cd "$(dirname "$0")/.." && pwd)"
PATCH="$SRC/packaging/raylib-6.2-win32-input.patch"
RL="$1"
cd "$RL"
if git apply --reverse --check "$PATCH" 2>/dev/null; then exit 0; fi
git apply "$PATCH"
echo "patched $RL/src/platforms/rcore_desktop_win32.c"
