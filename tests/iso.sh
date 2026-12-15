#!/usr/bin/env bash
# Runs Godot cut off from the desktop: empty environment (no WAYLAND_DISPLAY, no real DISPLAY,
# no DBus, no XDG_RUNTIME_DIR so no PipeWire), its own Xvfb, X11 driver, Dummy audio and a
# throwaway user data folder. Nothing can show up on the player's screen or speakers.
#   tests/iso.sh [VAR=value ...] -- --path . --script res://tests/shot_v56.gd
# ISO_SCREEN=1280x900 changes the virtual screen.
set -euo pipefail
envs=()
while [ $# -gt 0 ] && [ "$1" != "--" ]; do envs+=("$1"); shift; done
[ "${1:-}" = "--" ] && shift
data="$(mktemp -d /tmp/mrpg-iso.XXXXXX)"
mkdir -p "$data/home" "$data/godot"
trap 'rm -rf "$data"' EXIT
env -i HOME="$data/home" PATH=/usr/local/bin:/usr/bin:/bin LANG=C.UTF-8 \
    XDG_DATA_HOME="$data" XDG_CONFIG_HOME="$data/cfg" XDG_CACHE_HOME="$data/cache" \
    "${envs[@]}" \
    xvfb-run -a -s "-screen 0 ${ISO_SCREEN:-1280x900}x24 -nolisten tcp" \
    "${GODOT:-godot}" --display-driver x11 --audio-driver Dummy "$@"
