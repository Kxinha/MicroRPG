#!/usr/bin/env bash
# Guest drawing cost on a Horde floor: headless host (port 27877) + full game guest inside tests/iso.sh.
#   GODOT=... tests/mp_guest_draw.sh 95          (GUEST_MODE=solo for the same floor without network)
cd "$(dirname "$0")/.."
G=${GODOT:-godot}; HF=${1:-95}; T=${SOAK_TIME:-30}
D=$(mktemp -d /tmp/mrpg-gd.XXXXXX)
if [ "${GUEST_MODE:-}" != "solo" ]; then
	HOST_AS_MAIN=1 HOST_FIGHT=${HOST_FIGHT:-} XDG_DATA_HOME=$D SOAK_PORT=27877 SOAK_TIME=$((T + 10)) HF=$HF nice -n 19 $G --headless --path . --script res://tests/mp_horde_host.gd 2>&1 | grep -E "HOST|SCRIPT ERROR" &
	sleep 2
fi
GODOT=$G nice -n 19 tests/iso.sh MICRORPG_PROF=1 SOAK_PORT=27877 SOAK_TIME=$T HF=$HF GUEST_MODE=${GUEST_MODE:-} -- --path . --rendering-driver opengl3 --script res://tests/mp_guest_draw.gd 2>&1 | grep -E "GUEST|^  |SCRIPT ERROR"
wait; rm -rf "$D"
