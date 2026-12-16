#!/usr/bin/env bash
# Host + guest on a Horde floor (about 900 monsters) through tests/net_proxy.py, ports 27877/27878, throwaway data.
#   GODOT=... tests/mp_horde.sh 95 --delay 40 --kbps 1000
# usage: mp_horde.sh FLOOR [proxy options]
cd "$(dirname "$0")/.."
G=${GODOT:-godot}
D=$(mktemp -d /tmp/mrpg-horde.XXXXXX); export XDG_DATA_HOME=$D SOAK_TIME=${SOAK_TIME:-25} HF=$1; shift
python3 tests/net_proxy.py 27878 27877 --time $((SOAK_TIME + 8)) "$@" > $D/proxy.log &
SOAK_PORT=27877 nice -n 19 $G --headless --path . --script res://tests/mp_horde_host.gd 2>&1 | grep -E "HOST|SCRIPT ERROR" &
sleep 2
SOAK_PORT=27878 nice -n 19 $G --headless --path . --script res://tests/mp_horde_client.gd 2>&1 | grep -E "CLIENT|SCRIPT ERROR"
wait; tail -3 $D/proxy.log; rm -rf "$D"
