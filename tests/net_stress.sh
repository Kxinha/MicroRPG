#!/usr/bin/env bash
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Multiplayer stress test: a host and 5 guests (6 heroes) played by bots, no window.
#   tests/net_stress.sh                      on this PC over 127.0.0.1
#   NET=slow tests/net_stress.sh             in a podman container whose loopback has a real-world link:
#                                            DELAY (one way, default 40ms) and RATE (default 20mbit, the
#                                            host's upload shared by all guests), like a VPN over the internet
# Other knobs: SECS (40), FLOOR (31), CURSES ("horde,splitter"), STRONG=1 (heroes kill everything: gold,
# splits and numbers everywhere), OUT (logs, default /tmp/mrpg_netstress).
# Reads: host lines "H t=.. net=avg/max ms .. gN KB/s qKB" (q = what waits to be sent to that guest) and
# guest lines "G .. poll=avg/max ms rx=KB/s lag=ms" (lag = how old the newest state the guest has is).
set -euo pipefail
SRC="$(cd "$(dirname "$0")/.." && pwd)"
BASE="${MRPG7_BUILD:-/mnt/Samsung980Pro/ArchLinux/DESENVOLVIMENTO/microrpg7}"
BIN="$BASE/release/microrpg_netstress"
[ "${INNER:-0}" = 1 ] || [ -x "$BIN" ] || { echo "build it first: ./run.sh build release" >&2; exit 1; }
OUT="${OUT:-/tmp/mrpg_netstress}"; [ "${INNER:-0}" = 1 ] || { rm -rf "$OUT"; mkdir -p "$OUT"; }
SECS="${SECS:-40}" FLOOR="${FLOOR:-31}" CURSES="${CURSES-horde,splitter}" PORT="${PORT:-47911}"
STRONG_FLAG=""; [ "${STRONG:-0}" = 1 ] && STRONG_FLAG="--strong"

inner() { # $1 = folder with microrpg_netstress, $2 = logs folder
  local b="$1/microrpg_netstress" o="$2" cls=(Warrior Mage Rogue Ranger Cleric) pids=()
  "$b" host "$PORT" --guests 5 --seconds "$SECS" --floor "$FLOOR" --curses "$CURSES" $STRONG_FLAG > "$o/host.log" 2>&1 &
  local hp=$!
  sleep 0.5
  for i in 2 3 4 5 6; do
    "$b" join 127.0.0.1 "$PORT" --name "G$i" --class "${cls[$((i-2))]}" --seconds $((SECS + 15)) > "$o/g$i.log" 2>&1 &
    pids+=($!)
  done
  wait "$hp" || true
  sleep 3
  kill "${pids[@]}" 2>/dev/null || true
  wait 2>/dev/null || true
}

if [ "${NET:-local}" = slow ]; then
  DELAY="${DELAY:-40ms}" RATE="${RATE:-20mbit}"
  podman run --rm --cap-add NET_ADMIN -v "$BASE/release:/b:ro" -v "$OUT:/o" -v "$SRC/tests:/t:ro" \
    -e SECS="$SECS" -e FLOOR="$FLOOR" -e CURSES="$CURSES" -e PORT="$PORT" -e STRONG="${STRONG:-0}" -e INNER=1 \
    docker.io/archlinux/archlinux:base sh -c "tc qdisc add dev lo root netem delay $DELAY rate $RATE limit 100000 && bash /t/net_stress.sh"
elif [ "${INNER:-0}" = 1 ]; then
  inner /b /o
else
  inner "$BASE/release" "$OUT"
fi
[ "${INNER:-0}" = 1 ] && exit 0
echo "== host (every 5 s)"; awk 'NR % 5 == 0' "$OUT/host.log" | cut -c1-240
echo "== guest G2 (every 5 s)"; awk 'NR % 5 == 0' "$OUT/g2.log"
grep -h "disconnected" "$OUT"/g*.log | sort | uniq -c || true
