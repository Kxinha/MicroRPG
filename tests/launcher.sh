#!/bin/sh
# Checks packaging/microrpg-launcher.sh with a fake game (no Godot, no GPU, no window):
# a GPU without OpenGL 3.3 / ES 3.0 falls back to the software renderer and remembers it,
# a good GPU never does, exit codes pass through, MICRORPG_SOFTWARE_GL forces either way.
#   sh tests/launcher.sh
set -u
root="$(cd "$(dirname "$0")/.." && pwd)"
t="$(mktemp -d /tmp/mrpg-launcher.XXXXXX)"
trap 'rm -rf "$t"' EXIT
fails=0
ok() { if [ "$1" = 0 ]; then echo "[PASS] $2"; else echo "[FAIL] $2"; fails=$((fails + 1)); fi; }

cp "$root/packaging/microrpg-launcher.sh" "$t/MicroRPG.sh"
# The fake game: MODE=oldgpu fails like Godot on a GPU without GLES 3, MODE=good exits $CODE
cat > "$t/MicroRPG.x86_64" <<'FAKE'
#!/bin/sh
echo "run soft=${LIBGL_ALWAYS_SOFTWARE:-0} args=$*" >> "$CALLS"
if [ "${LIBGL_ALWAYS_SOFTWARE:-}" = 1 ]; then echo "software renderer"; exit 0; fi
case "$MODE" in
    oldgpu) echo "ERROR: Your video card drivers seem not to support the required OpenGL ES 3.0 version." >&2
            echo "ERROR: Could not initialize OpenGL ES." >&2; exit 1 ;;
    *) echo "hardware renderer"; exit "${CODE:-0}" ;;
esac
FAKE
chmod +x "$t/MicroRPG.sh" "$t/MicroRPG.x86_64"
export XDG_STATE_HOME="$t/state" CALLS="$t/calls"
mark="$t/state/microrpg/software-gl"

: > "$CALLS"; out="$(MODE=good "$t/MicroRPG.sh" 2>&1)"; rc=$?
ok "$([ $rc = 0 ] && [ ! -f "$mark" ] && [ "$(grep -c . "$CALLS")" = 1 ] && echo 0 || echo 1)" "a good GPU starts once, no software mark"
: > "$CALLS"; MODE=good CODE=3 "$t/MicroRPG.sh" >/dev/null 2>&1; rc=$?
ok "$([ $rc = 3 ] && [ ! -f "$mark" ] && echo 0 || echo 1)" "the game's exit code comes back (3)"
: > "$CALLS"; out="$(MODE=oldgpu "$t/MicroRPG.sh" --foo 2>&1)"; rc=$?
ok "$([ $rc = 0 ] && echo 0 || echo 1)" "an old GPU still starts (software renderer)"
ok "$([ -f "$mark" ] && echo 0 || echo 1)" "the software mark is written"
ok "$(grep -q 'soft=1 args=--foo' "$CALLS" && echo 0 || echo 1)" "the retry keeps the arguments"
: > "$CALLS"; MODE=oldgpu "$t/MicroRPG.sh" >/dev/null 2>&1; rc=$?
ok "$([ $rc = 0 ] && [ "$(cat "$CALLS")" = "run soft=1 args=" ] && echo 0 || echo 1)" "the next start goes straight to software"
touch -d "40 days ago" "$mark"
: > "$CALLS"; MODE=good "$t/MicroRPG.sh" >/dev/null 2>&1
ok "$([ "$(cat "$CALLS")" = "run soft=0 args=" ] && [ ! -f "$mark" ] && echo 0 || echo 1)" "a mark older than 30 days is tried again (a new GPU or driver)"
: > "$CALLS"; MODE=oldgpu MICRORPG_SOFTWARE_GL=0 "$t/MicroRPG.sh" >/dev/null 2>&1; rc=$?
ok "$([ $rc = 1 ] && [ ! -f "$mark" ] && echo 0 || echo 1)" "MICRORPG_SOFTWARE_GL=0 never falls back"
: > "$CALLS"; MODE=good MICRORPG_SOFTWARE_GL=1 "$t/MicroRPG.sh" >/dev/null 2>&1
ok "$(grep -q 'soft=1' "$CALLS" && echo 0 || echo 1)" "MICRORPG_SOFTWARE_GL=1 forces software"
: > "$CALLS"; MODE=oldgpu "$t/MicroRPG.sh" --headless >/dev/null 2>&1; rc=$?
ok "$([ $rc = 1 ] && [ "$(grep -c . "$CALLS")" = 1 ] && echo 0 || echo 1)" "--headless runs are passed straight through"
echo "=== RESULT: $fails failures ==="
[ "$fails" = 0 ]
