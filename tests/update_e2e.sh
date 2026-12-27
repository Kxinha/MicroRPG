#!/usr/bin/env bash
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# The in-game updater end to end (port of the Godot tests/update_e2e.sh): a local HTTP server plays
# the v7 branch with a fake MicroRPG 9.9.0. The installed game finds it, downloads and installs it,
# starts it from then on, and gives up on a version that never starts. No network, no window.
#   tests/update_e2e.sh
set -euo pipefail
SRC="$(cd "$(dirname "$0")/.." && pwd)"
BASE="${MRPG7_BUILD:-/mnt/Samsung980Pro/ArchLinux/DESENVOLVIMENTO/microrpg7}"
[ -d "$BASE/deps/raylib-src" ] || { echo "Raylib source missing in $BASE/deps, run ./run.sh build once" >&2; exit 1; }
OWN="$(sed -n 's/.*MRPG_VERSION = "\([0-9.]*\)".*/\1/p' "$SRC/src/core/net.h")"
GEN=""; command -v ninja >/dev/null && GEN="-G Ninja"

build() { # folder, extra cmake flags
  cmake -S "$SRC" -B "$BASE/$1" $GEN -DCMAKE_BUILD_TYPE=Release -DMRPG_SANITIZE=OFF $2 \
    -DFETCHCONTENT_SOURCE_DIR_RAYLIB="$BASE/deps/raylib-src" -DFETCHCONTENT_FULLY_DISCONNECTED=ON >/dev/null
  nice -n 10 cmake --build "$BASE/$1" -j"$(nproc)" --target microrpg >"$BASE/$1.log" 2>&1 || { tail -20 "$BASE/$1.log"; exit 1; }
}
echo "== building the installed game ($OWN) and a fake 9.9.0"
build e2e-old "-DMRPG_TEST_VERSION="
build e2e-new "-DMRPG_TEST_VERSION=9.9.0"
OLD="$BASE/e2e-old/microrpg"

T="$(mktemp -d /tmp/mrpg7-upd.XXXXXX)"
SRV=""
cleanup() { [ -n "$SRV" ] && kill "$SRV" 2>/dev/null; rm -rf "$T"; }
trap cleanup EXIT
mkdir -p "$T/srv/update" "$T/pay" "$T/home"
cp "$BASE/e2e-new/microrpg" "$T/pay/microrpg"
strip -s "$T/pay/microrpg"
cp -a "$SRC/assets" "$T/pay/assets"
ZIP="MicroRPG-9.9.0-linux-x86_64.zip"
python3 -I - "$T/srv/update/$ZIP" "$T/pay" <<'PY'
import os, sys, zipfile
out, root = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as zf:
    for cur, _, files in os.walk(root):
        for f in sorted(files):
            full = os.path.join(cur, f)
            zf.write(full, os.path.relpath(full, root))
PY
manifest() { # version sha
  python3 -I - "$1" "$2" "$(stat -c %s "$T/srv/update/$ZIP")" "$ZIP" > "$T/srv/update/manifest.json" <<'PY'
import json, sys
v, sha, size, name = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]
print(json.dumps({"version": v, "date": "2026-12-18", "notes": ["A test update"],
                  "files": {"linux": {"file": name, "sha256": sha, "size": size}}}))
PY
}
SHA="$(sha256sum "$T/srv/update/$ZIP" | cut -d' ' -f1)"
manifest 9.9.0 "$SHA"

PORT="$(python3 -I -c 'import socket; s=socket.socket(); s.bind(("127.0.0.1",0)); print(s.getsockname()[1])')"
python3 -I -m http.server "$PORT" --bind 127.0.0.1 --directory "$T/srv" >/dev/null 2>&1 &
SRV=$!
for _ in $(seq 1 50); do curl -fs "http://127.0.0.1:$PORT/update/manifest.json" >/dev/null 2>&1 && break; sleep 0.1; done
URL="http://127.0.0.1:$PORT/"

pass=0; fail=0
ok() { if [ "$1" = 0 ]; then echo "[PASS] $2"; pass=$((pass + 1)); else echo "[FAIL] $2 ($3)"; fail=$((fail + 1)); fi; }
run() { # data folder, url, args...
  local d="$1" u="$2"; shift 2
  env -i HOME="$T/home" XDG_DATA_HOME="$d" PATH=/usr/bin:/bin MICRORPG_UPDATE_URL="$u" "$OLD" "$@"
}
D="$T/d1"
out="$(run "$D" "$URL" --version)"; ok $([ "$out" = "$OWN" ]; echo $?) "the installed game says $OWN" "$out"
set +e
out="$(run "$D" "$URL" --check-update)"; rc=$?
ok $([ $rc = 10 ]; echo $?) "it finds 9.9.0 pending (exit 10)" "rc $rc: $out"
out="$(run "$D" "$URL" --update)"; rc=$?
ok $([ $rc = 0 ] && [[ "$out" == *"installed 9.9.0"* ]]; echo $?) "it downloads, checks and installs 9.9.0" "rc $rc: $out"
ok $([ -x "$D/microrpg7/updates/9.9.0/microrpg" ] && [ -f "$D/microrpg7/updates/9.9.0/assets/tiles.png" ]; echo $?) "the update sits in the data folder with its art" "-"
ok $([ ! -e "$D/microrpg7/updates/$ZIP" ]; echo $?) "the downloaded zip is removed" "-"
out="$(run "$D" "$URL" --version)"
ok $([ "$out" = "9.9.0" ]; echo $?) "the installed executable now starts 9.9.0" "$out"
out="$(run "$D" "$URL" --check-update)"; rc=$?
ok $([ $rc = 0 ]; echo $?) "9.9.0 is up to date" "rc $rc: $out"
out="$(run "$D" "http://127.0.0.1:1/" --check-update)"; rc=$?
ok $([ $rc = 0 ] || [ $rc = 2 ]; echo $?) "offline after updating: plays (no pending left)" "rc $rc: $out"

# a version that never reaches the menu: three tries, then the installed game again, never that one
printf '#!/bin/sh\nexit 1\n' > "$D/microrpg7/updates/9.9.0/microrpg"
for i in 1 2 3; do run "$D" "$URL" --version >/dev/null 2>&1; done
out="$(run "$D" "$URL" --version)"
ok $([ "$out" = "$OWN" ]; echo $?) "three failed starts fall back to $OWN" "$out"
ok $(grep -q '"bad":"9.9.0"' "$D/microrpg7/updates/state.json"; echo $?) "9.9.0 is marked bad" "$(cat "$D/microrpg7/updates/state.json")"
out="$(run "$D" "$URL" --check-update)"; rc=$?
ok $([ $rc = 1 ] && [[ "$out" == *"three times"* ]]; echo $?) "the menu says why instead of looping" "rc $rc: $out"
out="$(run "$D" "$URL" --update)"; rc=$? # installing it again on purpose gives it another chance
ok $([ $rc = 0 ] && [ "$(run "$D" "$URL" --version)" = "9.9.0" ]; echo $?) "Update again reinstalls it" "rc $rc: $out"

# a file with the wrong checksum is refused and nothing changes
manifest 9.9.0 "$(printf '0%.0s' $(seq 1 64))"
D="$T/d2"
out="$(run "$D" "$URL" --update)"; rc=$?
ok $([ $rc = 1 ] && [[ "$out" == *"wrong checksum"* ]]; echo $?) "a wrong checksum is refused" "rc $rc: $out"
ok $([ ! -e "$D/microrpg7/updates/9.9.0" ] && [ "$(run "$D" "$URL" --version)" = "$OWN" ]; echo $?) "and the game stays as it was" "-"
manifest 9.9.0 "$SHA"

# offline: plays; but a pending update seen once stays required
D="$T/d3"
out="$(run "$D" "http://127.0.0.1:1/" --check-update)"; rc=$?
ok $([ $rc = 2 ]; echo $?) "offline with nothing known: plays (exit 2)" "rc $rc: $out"
run "$D" "$URL" --check-update >/dev/null
out="$(run "$D" "http://127.0.0.1:1/" --check-update)"; rc=$?
ok $([ $rc = 10 ]; echo $?) "a known update stays required offline" "rc $rc: $out"

# an older manifest (a forge a few minutes behind) never asks to go back
manifest 7.0.0 "$SHA"
out="$(run "$T/d4" "$URL" --check-update)"; rc=$?
ok $([ $rc = 0 ]; echo $?) "an older manifest leaves the game alone" "rc $rc: $out"
# a manifest without this PC's file fails clearly
python3 -I -c 'import json,sys; print(json.dumps({"version":"9.9.0","files":{"windows":{"file":"x.zip","sha256":"'"$SHA"'","size":1}}}))' > "$T/srv/update/manifest.json"
out="$(run "$T/d5" "$URL" --check-update)"; rc=$?
ok $([ $rc = 1 ] && [[ "$out" == *"no file for this PC"* ]]; echo $?) "no file for this PC says so" "rc $rc: $out"
set -e

echo
echo "update e2e: $pass passed, $fail failed"
[ "$fail" = 0 ]
