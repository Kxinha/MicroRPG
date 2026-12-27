#!/bin/sh
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The online ranking client against the real server code: the Godot repo's worker.js runs in podman
# (node 22, node:sqlite in place of D1) and tests/online_check.cpp talks to it with curl.
#   tests/online.sh [path of the Godot micro-rpg checkout]
set -eu
SRC="$(cd "$(dirname "$0")/.." && pwd)"
GODOT="${1:-$HOME/Projects/micro-rpg}"
BASE="${MRPG7_BUILD:-/mnt/Samsung980Pro/ArchLinux/DESENVOLVIMENTO/microrpg7}"
PORT="${ONLINE_PORT:-27877}"
[ -f "$GODOT/server/worker.js" ] || { echo "no $GODOT/server/worker.js" >&2; exit 1; }
"$SRC/run.sh" build >/dev/null
name="mrpg7-rank-$$"
podman run -d --rm --name "$name" -p "127.0.0.1:$PORT:8787" \
  -v "$GODOT/server:/srv:ro,Z" -v "$SRC/tests/online_server.mjs:/srv-run/serve.mjs:ro,Z" \
  docker.io/library/node:22-alpine node --experimental-sqlite --no-warnings /srv-run/serve.mjs >/dev/null
trap 'podman stop -t 1 "$name" >/dev/null 2>&1 || true' EXIT
for i in $(seq 1 50); do curl -s "http://127.0.0.1:$PORT/top?board=deep" >/dev/null 2>&1 && break; sleep 0.2; done
"$BASE/debug/microrpg_online_check" "http://127.0.0.1:$PORT" "$(date -u +%Y-%m-%d)"
