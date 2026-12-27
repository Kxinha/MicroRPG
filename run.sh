#!/usr/bin/env bash
# One command for everything. Builds live on the Samsung disk, never on the system SSD.
#   ./run.sh              build (debug + sanitizers) and play
#   ./run.sh play [args]  same, with game options (--seed 5 --floor 3 --auto)
#   ./run.sh release      optimized build and play
#   ./run.sh build [release]  only build, never opens a window (debug by default)
#   ./run.sh test [name]  build and run the tests
#   ./run.sh sim [args]   bot plays with no window, text log (--seed --floor --ticks --every --class --map)
#   ./run.sh shot [args]  isolated screenshot (own Xvfb, never shows on the desktop) -> /tmp/mrpg7_shot.png
#   ./run.sh check        build, tests and a short simulation: run this before every commit
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
set -euo pipefail
SRC="$(cd "$(dirname "$0")" && pwd)"
BASE="${MRPG7_BUILD:-/mnt/Samsung980Pro/ArchLinux/DESENVOLVIMENTO/microrpg7}"
if [[ "$BASE" == /mnt/Samsung980Pro/* ]] && ! mountpoint -q /mnt/Samsung980Pro; then
  echo "The Samsung disk is not mounted. Not building on the system SSD." >&2; exit 1
fi
gen() { command -v ninja >/dev/null && echo "-G Ninja" || true; }
# Raylib's source is downloaded once into $BASE/deps/raylib-src; every build folder compiles its own
# copy (one shared Raylib build folder let the Windows build break the next Linux build)
raylib_opts() {
  if [ -d "$BASE/deps/raylib-src" ]; then echo "-DFETCHCONTENT_SOURCE_DIR_RAYLIB=$BASE/deps/raylib-src"
  else echo "-DFETCHCONTENT_BASE_DIR=$BASE/deps"; fi
}

build() { # $1 = debug|release
  local dir="$BASE/$1" type=Debug san=ON
  [ "$1" = release ] && type=Release san=OFF
  # (re)configure a new folder, or one made when the Raylib build folder was shared
  if [ ! -f "$dir/CMakeCache.txt" ] || grep -q "^raylib_BINARY_DIR:STATIC=$BASE/deps/" "$dir/CMakeCache.txt"; then
    rm -rf "$dir"
    cmake -S "$SRC" -B "$dir" $(gen) -DCMAKE_BUILD_TYPE=$type -DMRPG_SANITIZE=$san $(raylib_opts) >/dev/null
  fi
  if ! nice -n 10 cmake --build "$dir" -j"$(nproc)" >"$dir/build.log" 2>&1; then
    grep -E 'error|Error' "$dir/build.log" | head -30 >&2; echo "BUILD FAILED (full log $dir/build.log)" >&2; exit 1
  fi
  grep -E 'warning' "$dir/build.log" | grep -v '_deps' | head -20 >&2 || true
  echo "$dir"
}

# Mesa and X libraries leak a little on purpose; only our own code must be clean
export ASAN_OPTIONS="${ASAN_OPTIONS:-detect_leaks=1:abort_on_error=0}"
# (copied next to the builds: the sanitizer options cannot hold the space of the project folder)
mkdir -p "$BASE" && cp "$SRC/tools/lsan.supp" "$BASE/lsan.supp"
export LSAN_OPTIONS="${LSAN_OPTIONS:-suppressions=$BASE/lsan.supp:print_suppressions=0}"
export UBSAN_OPTIONS="${UBSAN_OPTIONS:-print_stacktrace=1}"

cmd="${1:-play}"; shift || true
case "$cmd" in
  play)    d=$(build debug); exec "$d/microrpg" "$@" ;;
  release) d=$(build release); exec "$d/microrpg" "$@" ;;
  build)   build "${1:-debug}" ;;
  test)    d=$(build debug); exec "$d/microrpg_tests" "$@" ;;
  sim)     d=$(build debug); exec "$d/microrpg_sim" "$@" ;;
  shot)
    d=$(build debug)
    out="${SHOT:-/tmp/mrpg7_shot.png}"
    tmp="$(mktemp -d /tmp/mrpg7-iso.XXXXXX)"; trap 'rm -rf "$tmp"' EXIT
    env -i HOME="$tmp" PATH=/usr/bin:/bin LANG=C.UTF-8 XDG_RUNTIME_DIR="$tmp" \
      ASAN_OPTIONS="$ASAN_OPTIONS" LSAN_OPTIONS="$LSAN_OPTIONS" UBSAN_OPTIONS="$UBSAN_OPTIONS" \
      xvfb-run -a -s "-screen 0 ${ISO_SCREEN:-1280x720}x24 -nolisten tcp" \
      "$d/microrpg" --shot "$out" "$@" ;;
  check)
    d=$(build debug)
    "$d/microrpg_tests"
    "$d/microrpg_sim" --seed 1337 --ticks 20000 --every 0 | tail -3
    sh "$(dirname "$0")/tests/launcher.sh"
    echo "check OK" ;;
  *) sed -n '2,11p' "$0"; exit 1 ;;
esac
