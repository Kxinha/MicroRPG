#!/usr/bin/env bash
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Builds the Linux release binaries in an AlmaLinux 8 box (glibc 2.28, GCC 14), so they run
# on every distro from 2018 on: Debian 10, Ubuntu 20.04, RHEL/Alma 8, openSUSE Leap 15 and newer.
# A binary built on this Arch PC asked for glibc 2.43 and opened only on the newest distros.
#   tools/build-linux.sh   ->  $BASE/el8-x64/microrpg (x86_64) and $BASE/el8-x86/microrpg (i686)
set -euo pipefail
SRC="$(cd "$(dirname "$0")/.." && pwd)"
BASE="${MRPG7_BUILD:-/mnt/Samsung980Pro/ArchLinux/DESENVOLVIMENTO/microrpg7}"
IMAGE=localhost/mrpg7-build-el8:1
if [[ "$BASE" == /mnt/Samsung980Pro/* ]] && ! mountpoint -q /mnt/Samsung980Pro; then
  echo "The Samsung disk is not mounted. Not building on the system SSD." >&2; exit 1
fi
command -v podman >/dev/null || { echo "podman is needed for the Linux release build" >&2; exit 1; }
[ -d "$BASE/deps/raylib-src" ] || { echo "Raylib source missing in $BASE/deps, run ./run.sh build once" >&2; exit 1; }
podman image exists "$IMAGE" ||
  podman build -t "$IMAGE" -f "$SRC/packaging/linux-build/Containerfile" "$SRC/packaging/linux-build" >&2

nice -n 10 podman run --rm -v "$SRC:/src:ro" -v "$BASE:/b" "$IMAGE" bash -c '
  set -e
  source /opt/rh/gcc-toolset-14/enable
  build() { # build DIR [cmake options]
    d="$1"; shift
    cmake -S /src -B "/b/$d" -DCMAKE_BUILD_TYPE=Release -DMRPG_SANITIZE=OFF -DMRPG_PORTABLE=ON -DMRPG_UPDATES=ON \
      -DFETCHCONTENT_SOURCE_DIR_RAYLIB=/b/deps/raylib-src -DFETCHCONTENT_FULLY_DISCONNECTED=ON "$@" \
      >"/b/$d.cfg.log" 2>&1 || { tail -n 30 "/b/$d.cfg.log"; exit 1; }
    cmake --build "/b/$d" -j"$(nproc)" --target microrpg >"/b/$d.build.log" 2>&1 ||
      { grep -E "error|Error" "/b/$d.build.log" | head -n 30; exit 1; }
  }
  build el8-x64
  build el8-x86 -DCMAKE_TOOLCHAIN_FILE=/src/packaging/toolchain-linux32.cmake
' >&2

# refuse binaries that would not start on the old distros
for f in "$BASE/el8-x64/microrpg" "$BASE/el8-x86/microrpg"; do
  need="$(objdump -T "$f" | grep -o 'GLIBC_[0-9.]*' | sort -Vu | tail -n 1)"
  if [ "$(printf '%s\n' "$need" GLIBC_2.28 | sort -V | tail -n 1)" != GLIBC_2.28 ]; then
    echo "$f needs $need, more than glibc 2.28" >&2; exit 1
  fi
  if readelf -d "$f" | grep -q 'libstdc++'; then echo "$f links libstdc++ from the system" >&2; exit 1; fi
done
echo "Linux binaries OK (glibc 2.28, libstdc++ inside):" >&2
ls -l "$BASE/el8-x64/microrpg" "$BASE/el8-x86/microrpg" >&2
