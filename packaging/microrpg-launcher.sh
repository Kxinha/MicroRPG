#!/bin/sh
# MicroRPG launcher for Linux (AppImage AppRun, /usr/bin/microrpg, MicroRPG.sh of the zip).
#
# Godot needs OpenGL 3.3 or OpenGL ES 3.0. GPUs from before about 2010 (Intel
# GMA and the first "HD Graphics", Radeon X1000, GeForce 7) only have 2.1, and
# the game then stops with "Your video card drivers seem not to support the
# required OpenGL ES 3.0 version". When that happens this script starts it
# again with Mesa's software renderer (llvmpipe), slower but it works, and
# remembers it for 30 days so later starts go straight there.
#
#   MICRORPG_SOFTWARE_GL=1   always the software renderer
#   MICRORPG_SOFTWARE_GL=0   never (the plain engine behaviour)

here="$(dirname "$(readlink -f "$0")")"
bin=""
for c in "$here/MicroRPG.x86_64" "$here/usr/bin/MicroRPG.x86_64" "$here/../lib/microrpg/MicroRPG.x86_64"; do
    if [ -x "$c" ]; then bin="$c"; break; fi
done
if [ -z "$bin" ]; then
    echo "MicroRPG.x86_64 not found next to $0" >&2
    exit 127
fi

software() {
    export LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe
    exec "$bin" "$@"
}

state="${XDG_STATE_HOME:-$HOME/.local/state}/microrpg"
mark="$state/software-gl"

case "${MICRORPG_SOFTWARE_GL:-}" in
    1) software "$@" ;;
    0) exec "$bin" "$@" ;;
esac
# Command line runs with no window, or an explicit driver, are left alone.
for a in "$@"; do
    case "$a" in
        --headless|--rendering-driver|--display-driver|--version|--help|-h) exec "$bin" "$@" ;;
    esac
done
if [ -n "${LIBGL_ALWAYS_SOFTWARE:-}" ]; then exec "$bin" "$@"; fi
if [ -f "$mark" ] && [ -n "$(find "$mark" -mtime -30 2>/dev/null)" ]; then software "$@"; fi
rm -f "$mark"

log="$(mktemp "${TMPDIR:-/tmp}/microrpg.XXXXXX")" || exec "$bin" "$@"
rc="$log.rc"
# tee keeps the output on a terminal; the exit code comes back through a file
{ "$bin" "$@"; echo $? > "$rc"; } 2>&1 | tee "$log"
code="$(cat "$rc" 2>/dev/null || echo 1)"
if [ "$code" != 0 ] && grep -q "Could not initialize OpenGL" "$log" 2>/dev/null; then
    rm -f "$log" "$rc"
    mkdir -p "$state" && date > "$mark"
    echo "MicroRPG: this GPU lacks OpenGL 3.3 / ES 3.0, starting with the software renderer" >&2
    software "$@"
fi
rm -f "$log" "$rc"
exit "$code"
