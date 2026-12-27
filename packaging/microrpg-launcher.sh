#!/bin/sh
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# MicroRPG 7 Linux launcher (AppImage AppRun, /usr/bin/microrpg, MicroRPG.sh).
# Runs on OpenGL 2.1+ GPUs. When the GPU driver gives no OpenGL 2.1 the game exits
# with code 3 and this script starts it once more with Mesa's software OpenGL.
#   MICRORPG_SOFTWARE_GL=1   always software OpenGL (llvmpipe)
#   MICRORPG_SOFTWARE_GL=0   never retry with software OpenGL

self="$(readlink -f "$0")"
here="$(dirname "$self")"
bin=""
# /usr/bin/microrpg is this script itself, so never pick a candidate that
# resolves to $self (that was an endless exec loop with no window).
for c in "$here/../lib/microrpg/microrpg" "$here/usr/lib/microrpg/microrpg" "$here/microrpg" "$here/usr/bin/microrpg"; do
    if [ -x "$c" ] && [ "$(readlink -f "$c")" != "$self" ]; then bin="$c"; break; fi
done
if [ -z "$bin" ]; then
    echo "microrpg binary not found next to $0" >&2
    exit 127
fi

soft() {
    LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe exec "$bin" "$@"
}
case "${MICRORPG_SOFTWARE_GL:-}" in
    1) soft "$@" ;;
    0) exec "$bin" "$@" ;;
esac

"$bin" "$@"
rc=$?
if [ "$rc" -eq 3 ]; then
    echo "MicroRPG: no OpenGL 2.1 from the GPU driver, trying Mesa's software OpenGL" >&2
    soft "$@"
fi
exit "$rc"
