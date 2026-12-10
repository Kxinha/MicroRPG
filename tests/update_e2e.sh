#!/usr/bin/env bash
# End to end test of the update system with REAL exported executables and a
# local web server standing in for GitHub/GitLab (MICRORPG_UPDATE_URL).
# Every case runs with its own XDG_DATA_HOME, so real saves are never touched.
#
#   tests/update_e2e.sh        (Godot 4.7.2 + export templates, python3)
#
# Cases: check only, code update install + restart (new class_name inside),
# --version, damaged pack, crash loop fallback, offline, wrong checksum from
# the server, and a build update of a portable copy (executable swap).
source "$(dirname "$0")/../tools/common.sh"
check_engine

T=/tmp/microrpg-e2e
rm -rf "$T"; mkdir -p "$T/srv/update" "$T/base"
BASE="$(base_version)"; BUILD="$(build_number)"
NEXT="${BASE%.*}.$(( ${BASE##*.} + 1 ))"
NEXT2="${BASE%.*}.$(( ${BASE##*.} + 2 ))"
PASS=0; FAIL=0
ok()   { PASS=$((PASS + 1)); printf '\033[32m[PASS]\033[0m %s\n' "$*"; }
bad()  { FAIL=$((FAIL + 1)); printf '\033[31m[FAIL]\033[0m %s\n' "$*"; }
expect() { # expect "text" file "description"
    if grep -qF -- "$1" "$2"; then ok "$3"; else bad "$3 (wanted: $1)"; sed 's/^/    /' "$2" | tail -n 15; fi
}
# Runs the game and waits for it AND any restarted copy (they share stdout).
run() { # run OUTFILE DATA_DIR EXE ARGS...
    local out="$1" data="$2" exe="$3"; shift 3
    mkdir -p "$data"
    ( set +e; MICRORPG_UPDATE_URL="${URL_OVERRIDE:-$URL}" XDG_DATA_HOME="$data" timeout 60 "$exe" --headless "$@" 2>&1; echo "exit=$?" ) | cat > "$out"
}
upd_dir() { echo "$1/godot/app_userdata/MicroRPG/updates"; }

msg "exporting the base executable ($BASE, build $BUILD)"
"$GODOT" --headless --path . --export-release Linux "$T/base/MicroRPG.x86_64" >/dev/null 2>&1 || true
[ -x "$T/base/MicroRPG.x86_64" ] || die "export failed"
EXE="$T/base/MicroRPG.x86_64"

msg "making code update $NEXT (adds a new class_name)"
STAGE="$T/stage"
mkdir -p "$STAGE"
git ls-files -co --exclude-standard 2>/dev/null | grep -vE '^(build|dist|docs|update)/' | tar -cf - -T - | tar -xf - -C "$STAGE" 2>/dev/null \
    || cp -r $(ls -A | grep -vE '^(build|dist|\.godot|\.git|docs|update)$') "$STAGE/"
printf 'class_name E2EMarker\nextends RefCounted\nconst TEXT := "E2E: new code is running"\n' > "$STAGE/e2e_marker.gd"
python3 - "$STAGE/main.gd" <<'PY'
import sys; p = sys.argv[1]; s = open(p).read()
s = s.replace("func _ready() -> void:\n", "func _ready() -> void:\n\tprint(E2EMarker.TEXT)\n", 1)
open(p, "w").write(s)
PY
(cd "$STAGE" && "$GODOT" --headless --path . --import >/dev/null 2>&1; "$GODOT" --headless --path . --export-pack "Update pack" "$T/srv/update/MicroRPG-$NEXT.zip" >/dev/null 2>&1) || true
[ -s "$T/srv/update/MicroRPG-$NEXT.zip" ] || die "pack export failed"
write_manifest() { # version min_build pack release_version [asset]
    python3 - "$T/srv/update/manifest.json" "$@" <<'PY'
import hashlib, json, os, sys
out, version, min_build, pack, rel = sys.argv[1:6]
asset = sys.argv[6] if len(sys.argv) > 6 else ""
d = os.path.dirname(out)
sha = lambda p: hashlib.sha256(open(p, "rb").read()).hexdigest()
m = {"version": version, "min_build": int(min_build), "notes": ["e2e test update"],
     "pack": {"file": pack, "sha256": sha(os.path.join(d, pack)), "size": os.path.getsize(os.path.join(d, pack))},
     "release": {"version": rel, "assets": {}, "sizes": {}}}
if asset:
    m["release"]["assets"][os.path.basename(asset)] = sha(asset)
    m["release"]["sizes"][os.path.basename(asset)] = os.path.getsize(asset)
json.dump(m, open(out, "w"), indent=2)
PY
}
write_manifest "$NEXT" "$BUILD" "MicroRPG-$NEXT.zip" "$BASE"

PORT=$(( 20000 + RANDOM % 20000 ))
URL="http://127.0.0.1:$PORT/"
python3 -m http.server --bind 127.0.0.1 "$PORT" -d "$T/srv" >/dev/null 2>&1 &
SRV=$!
trap 'kill $SRV 2>/dev/null; pkill -f "$T/" 2>/dev/null || true' EXIT
sleep 1

msg "A: check only"
run "$T/a.txt" "$T/d1" "$EXE" -- --check-update
expect "update: pack $NEXT pending (running $BASE)" "$T/a.txt" "check finds the code update"
expect "exit=10" "$T/a.txt" "check exits 10 while an update is pending"

URL_OVERRIDE="http://127.0.0.1:1/" run "$T/a-offline.txt" "$T/d1" "$EXE" -- --check-update
expect "exit=10" "$T/a-offline.txt" "a known pending update stays mandatory offline"

msg "B: install the code update"
run "$T/b.txt" "$T/d1" "$EXE" -- --update
expect "update: installed, restarting" "$T/b.txt" "pack downloaded, verified and recorded"
expect "E2E: new code is running" "$T/b.txt" "restarted game runs the new code (new class_name works)"
expect "update: up to date ($NEXT)" "$T/b.txt" "restarted game is up to date"
run "$T/b2.txt" "$T/d1" "$EXE" -- --version
expect "MicroRPG $NEXT (build $BUILD, update pack)" "$T/b2.txt" "--version reports the pack"

msg "C: damaged pack on disk"
printf 'x' >> "$(upd_dir "$T/d1")/MicroRPG-$NEXT.zip"
run "$T/c.txt" "$T/d1" "$EXE" -- --version
expect "MicroRPG $BASE (build $BUILD)" "$T/c.txt" "damaged pack is not mounted, built-in code runs"
run "$T/c2.txt" "$T/d1" "$EXE" -- --update
expect "update: up to date ($NEXT)" "$T/c2.txt" "the update is downloaded again"

msg "D: a pack that never reaches the menu"
python3 - "$(upd_dir "$T/d1")/state.json" <<'PY'
import json, sys; p = sys.argv[1]; s = json.load(open(p)); s["tries"] = 2; json.dump(s, open(p, "w"))
PY
run "$T/d.txt" "$T/d1" "$EXE" -- --version
expect "MicroRPG $BASE (build $BUILD)" "$T/d.txt" "after 2 failed starts the pack is dropped"
run "$T/d2.txt" "$T/d1" "$EXE" -- --check-update
expect "update failed to start" "$T/d2.txt" "failed pack is reported"
expect "exit=1" "$T/d2.txt" "failed mandatory update keeps play blocked"

msg "E: offline"
URL_OVERRIDE="http://127.0.0.1:1/" run "$T/e.txt" "$T/d2" "$EXE" -- --check-update
expect "Could not check for updates" "$T/e.txt" "offline is reported"
expect "exit=2" "$T/e.txt" "offline does not block the game"

msg "F: server sends a file with the wrong checksum"
cp "$T/srv/update/MicroRPG-$NEXT.zip" "$T/good.zip"
printf 'tampered' >> "$T/srv/update/MicroRPG-$NEXT.zip"
run "$T/f.txt" "$T/d3" "$EXE" -- --update
expect "wrong checksum" "$T/f.txt" "tampered pack is refused"
expect "exit=1" "$T/f.txt" "and nothing is installed"
[ ! -e "$(upd_dir "$T/d3")/state.json" ] && ok "no state.json written" || bad "state.json written for a bad pack"
cp "$T/good.zip" "$T/srv/update/MicroRPG-$NEXT.zip"

msg "G: build update of a portable copy ($NEXT2, build $((BUILD + 1)))"
STAGE2="$T/stage2"; cp -r "$STAGE" "$STAGE2"; rm -rf "$STAGE2/.godot"
sed -i "s/^const BASE_VERSION := \".*\"/const BASE_VERSION := \"$NEXT2\"/; s/^const BUILD := [0-9]*/const BUILD := $((BUILD + 1))/" "$STAGE2/boot.gd"
mkdir -p "$T/srv/releases/v$NEXT2" "$T/b2"
(cd "$STAGE2" && "$GODOT" --headless --path . --import >/dev/null 2>&1; "$GODOT" --headless --path . --export-release Linux "$T/b2/MicroRPG.x86_64" >/dev/null 2>&1) || true
ZIP="$T/srv/releases/v$NEXT2/MicroRPG-$NEXT2-linux-x86_64.zip"
(cd "$T/b2" && make_zip "$ZIP" MicroRPG.x86_64)
cp "$T/srv/update/MicroRPG-$NEXT.zip" "$T/srv/update/MicroRPG-$NEXT2.zip"
write_manifest "$NEXT2" "$((BUILD + 1))" "MicroRPG-$NEXT2.zip" "$NEXT2" "$ZIP"
mkdir -p "$T/portable"; cp "$EXE" "$T/portable/MicroRPG.x86_64"
run "$T/g.txt" "$T/d4" "$T/portable/MicroRPG.x86_64" -- --update
expect "update: build $NEXT2 pending" "$T/g.txt" "build update found (min_build)"
expect "update: up to date ($NEXT2)" "$T/g.txt" "new executable restarted and is up to date"
run "$T/g2.txt" "$T/d4" "$T/portable/MicroRPG.x86_64" -- --version
expect "MicroRPG $NEXT2 (build $((BUILD + 1)))" "$T/g2.txt" "the file on disk is the new executable"
[ ! -e "$T/portable/MicroRPG.x86_64.old" ] && ok "no leftovers next to the executable" || bad ".old left behind"

if grep -lq "OpenGL API" "$T"/*.txt; then bad "a restarted copy opened a window (lost --headless)"; else ok "every restart stayed headless"; fi

echo
if [ "$FAIL" = 0 ]; then msg "update e2e: $PASS checks passed"; else die "update e2e: $FAIL of $((PASS + FAIL)) checks failed (logs in $T)"; fi
