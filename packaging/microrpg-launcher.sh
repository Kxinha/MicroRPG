#!/bin/sh
# MicroRPG 7.0 Linux launcher (AppImage AppRun, /usr/bin/microrpg, MicroRPG.sh).
# Runs on OpenGL 2.1+ GPUs; set MICRORPG_SOFTWARE_GL=1 to force llvmpipe.

here="$(dirname "$(readlink -f "$0")")"
bin=""
for c in "$here/microrpg" "$here/usr/bin/microrpg" "$here/../lib/microrpg/microrpg"; do
    if [ -x "$c" ]; then bin="$c"; break; fi
done
if [ -z "$bin" ]; then
    echo "microrpg binary not found next to $0" >&2
    exit 127
fi

if [ "${MICRORPG_SOFTWARE_GL:-0}" = "1" ]; then
    export LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe
fi

exec "$bin" "$@"
