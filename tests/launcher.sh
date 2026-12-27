#!/bin/sh
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Checks packaging/microrpg-launcher.sh with a stub game, no window:
#   it finds the game in the package, zip and AppImage layouts, never runs itself
#   (7.0.0 looped forever as /usr/bin/microrpg), passes the arguments on, and
#   retries once with software OpenGL when the game exits with code 3 (no OpenGL 2.1).
#   tests/launcher.sh        (part of ./run.sh check)
set -u
SRC="$(cd "$(dirname "$0")/.." && pwd)"
L="$SRC/packaging/microrpg-launcher.sh"
T="$(mktemp -d /tmp/mrpg7-launcher.XXXXXX)"
trap 'rm -rf "$T"' EXIT
fails=0; n=0
ok()  { n=$((n + 1)); }
bad() { n=$((n + 1)); fails=$((fails + 1)); echo "FAIL launcher: $*"; }

# the stub game: logs one line per run, exits 3 without software OpenGL when STUB_NOGL=1
stub() {
    mkdir -p "$(dirname "$1")"
    cat >"$1" <<'EOS'
#!/bin/sh
echo "run soft=${LIBGL_ALWAYS_SOFTWARE:-0} args=$*" >>"$STUB_LOG"
if [ "${STUB_NOGL:-0}" = 1 ] && [ "${LIBGL_ALWAYS_SOFTWARE:-0}" != 1 ]; then exit 3; fi
exit "${STUB_RC:-0}"
EOS
    chmod 755 "$1"
}
launcher() { mkdir -p "$(dirname "$1")"; cp "$L" "$1"; chmod 755 "$1"; }
# go NAME EXPECTED_RC EXPECTED_LOG COMMAND...: runs the launcher with a timeout (a loop fails here)
go() {
    name="$1"; want_rc="$2"; want_log="$3"; shift 3
    : >"$T/log"
    STUB_LOG="$T/log" timeout 5 "$@" >/dev/null 2>&1
    rc=$?
    got="$(cat "$T/log")"
    if [ "$rc" = "$want_rc" ] && [ "$got" = "$want_log" ]; then ok
    else bad "$name: rc $rc (want $want_rc), log [$got] (want [$want_log])"; fi
}

# 1. deb, rpm and pacman: /usr/bin/microrpg is the launcher, the game is in /usr/lib/microrpg
launcher "$T/pkg/usr/bin/microrpg"; stub "$T/pkg/usr/lib/microrpg/microrpg"
go "package layout" 0 "run soft=0 args=--seed 5" "$T/pkg/usr/bin/microrpg" --seed 5
# 2. a symlink to the launcher from another folder still finds the game
mkdir -p "$T/links"; ln -s "$T/pkg/usr/bin/microrpg" "$T/links/microrpg"
go "symlink" 0 "run soft=0 args=" "$T/links/microrpg"
# 3. portable zip: MicroRPG.sh next to the game
launcher "$T/zip/MicroRPG.sh"; stub "$T/zip/microrpg"
go "zip layout" 0 "run soft=0 args=a b" "$T/zip/MicroRPG.sh" "a b"
# 4. AppImage: AppRun with the game in usr/bin
launcher "$T/app/AppRun"; stub "$T/app/usr/bin/microrpg"
go "AppImage layout" 0 "run soft=0 args=" "$T/app/AppRun"
# 5. only the launcher, no game: a clear error, never itself in a loop
launcher "$T/lonely/usr/bin/microrpg"
go "no game" 127 "" "$T/lonely/usr/bin/microrpg"
# 6. no OpenGL 2.1 (exit 3): one more try with software OpenGL
go "software retry" 0 "run soft=0 args=x
run soft=1 args=x" env STUB_NOGL=1 "$T/pkg/usr/bin/microrpg" x
# 7. other exit codes are passed on, no retry
go "exit code" 1 "run soft=0 args=" env STUB_RC=1 "$T/pkg/usr/bin/microrpg"
# 8. MICRORPG_SOFTWARE_GL=1 goes straight to software OpenGL, =0 never retries
go "forced software" 0 "run soft=1 args=" env MICRORPG_SOFTWARE_GL=1 "$T/pkg/usr/bin/microrpg"
go "no retry" 3 "run soft=0 args=" env STUB_NOGL=1 MICRORPG_SOFTWARE_GL=0 "$T/pkg/usr/bin/microrpg"

if [ "$fails" -eq 0 ]; then echo "launcher: $n checks passed"; else echo "launcher: $fails of $n checks failed"; exit 1; fi
