#!/usr/bin/env bash
# Host and guest talk through a UDP relay (tests/net_proxy.py) that acts like a bad VPN (loss, lag, narrow pipe, blackouts).
# A guest prints when the host goes quiet, when it reconnects and which hero it got back.
#   tests/net_soak.sh [proxy options]   e.g.  --loss 0.05 --delay 80 --jitter 30 --kbps 400 --blackout 20:3
# Never uses port 7777 and keeps its data in a throwaway folder.
set -u
cd "$(dirname "$0")/.."
T=${SOAK_TIME:-60}; HP=${HOST_PORT:-27777}; PP=${PROXY_PORT:-27778}
D=$(mktemp -d /tmp/mrpg-soak.XXXXXX)
export XDG_DATA_HOME=$D SOAK_TIME=$T
python3 tests/net_proxy.py "$PP" "$HP" --time $((T + 8)) "$@" &
SOAK_PORT=$HP SOAK_HOST_QUIT=${SOAK_HOST_QUIT:-} nice -n 15 godot --headless --path . --script res://tests/net_soak_host.gd 2>&1 | grep -E "HOST|ERROR" &
sleep 1.5
SOAK_PORT=$PP nice -n 15 godot --headless --path . --script res://tests/net_soak_client.gd 2>&1 | grep -E "CLIENT|ERROR"
wait
rm -rf "$D"
