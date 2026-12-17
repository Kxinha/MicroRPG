# Shared helpers for tools/*.sh (sourced, not run).
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

GODOT="${GODOT:-godot}"
# The engine the release executables are built with. Code updates must be
# exported with the same one, so packs and executables always match.
ENGINE_WANTED="4.7.2.stable"

msg()  { printf '\033[1;32m==>\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33m!!\033[0m %s\n' "$*" >&2; }
die()  { printf '\033[1;31mxx\033[0m %s\n' "$*" >&2; exit 1; }

base_version() { sed -n 's/^const BASE_VERSION := "\(.*\)"$/\1/p' boot.gd; }
build_number() { sed -n 's/^const BUILD := \([0-9][0-9]*\)$/\1/p' boot.gd; }
manifest_get() { python3 tools/manifest.py get "$1"; }

# 0 when $1 > $2 (dotted versions)
version_gt() { [ "$1" != "$2" ] && [ "$(printf '%s\n%s\n' "$1" "$2" | sort -V | tail -n1)" = "$1" ]; }

engine_version() {
    local v
    v="$("$GODOT" --version 2>/dev/null | head -n1)"
    # "4.7.2.stable.arch_linux.ed1daf0bf" -> "4.7.2.stable"
    printf '%s\n' "$v" | cut -d. -f1-4
}

check_engine() {
    command -v "$GODOT" >/dev/null || die "Godot not found (set GODOT=/path/to/godot)"
    local e
    e="$(engine_version)"
    [ "$e" = "$ENGINE_WANTED" ] || die "Godot $e found, this project exports with $ENGINE_WANTED"
}

# Tests never touch the player's real saves: user:// goes to a temp dir.
run_tests() {
    local data
    data="$(mktemp -d /tmp/microrpg-tests.XXXXXX)"
    mkdir -p "$data/godot"
    msg "tests (user data in $data)"
    XDG_DATA_HOME="$data" "$GODOT" --headless --path . --import >/dev/null 2>&1 || true
    for t in tests/test_world.gd tests/test_v56.gd tests/test_v57.gd tests/test_v58.gd tests/test_v59.gd tests/test_v60.gd tests/test_v61.gd tests/test_v62.gd tests/test_v63.gd tests/test_v64.gd tests/test_v65.gd tests/test_v66.gd tests/test_v67.gd tests/test_v69.gd tests/test_v70.gd tests/test_updater.gd tests/test_net_version.gd tests/test_net_save.gd tests/test_net_floats.gd tests/test_v71.gd tests/test_v72.gd tests/test_v73.gd tests/test_v74.gd tests/test_v75.gd tests/test_v76.gd tests/test_v77.gd tests/test_v78.gd tests/test_v79.gd tests/test_v80.gd tests/test_v81.gd tests/test_v82.gd tests/test_v83.gd tests/test_v84.gd; do
        local out
        out="$(XDG_DATA_HOME="$data" timeout 600 "$GODOT" --headless --path . --script "res://$t" 2>&1)" || true
        if printf '%s\n' "$out" | grep -qE 'Parse Error|Compile Error' || ! printf '%s\n' "$out" | grep -q '=== RESULT: 0 failures ==='; then
            printf '%s\n' "$out" | grep -E 'FAIL|ERROR' | head -n 30 >&2
            die "$t failed"
        fi
        msg "  $t: $(printf '%s\n' "$out" | grep -c '^\[PASS\]') checks passed"
    done
    # the Linux launcher's fallback to software OpenGL (a fake game, no Godot needed)
    local lo
    lo="$(sh tests/launcher.sh 2>&1)" || { printf '%s\n' "$lo" | grep FAIL >&2; die "tests/launcher.sh failed"; }
    msg "  tests/launcher.sh: $(printf '%s\n' "$lo" | grep -c '^\[PASS\]') checks passed"
    rm -rf "$data"
}

# Exports the code update pack (plain text scripts, see export_presets.cfg).
export_pack() {
    local version="$1" out="update/MicroRPG-$1.zip"
    find update -maxdepth 1 -name 'MicroRPG-*.zip' ! -name "MicroRPG-$version.zip" -delete
    rm -f "$out"
    local data; data="$(mktemp -d /tmp/microrpg-export.XXXXXX)" # Godot's logs go there, not to the player's folder
    XDG_DATA_HOME="$data" "$GODOT" --headless --path . --export-pack "Update pack" "$out" >/dev/null 2>&1 || true
    rm -rf "$data"
    [ -s "$out" ] || die "export of the update pack failed"
    printf '%s\n' "$out"
}

# Files baked into the executable that a code update can't change.
FROZEN_FILES=(boot.gd project.godot export_presets.cfg)

# Prints the frozen files that changed since tag $1, ignoring the two version
# lines in boot.gd that every release rewrites.
frozen_changes() {
    local tag="$1" f
    git rev-parse -q --verify "refs/tags/$tag" >/dev/null || return 0
    for f in "${FROZEN_FILES[@]}"; do
        if [ "$f" = boot.gd ]; then
            if git diff "$tag" -- boot.gd | grep '^[-+][^-+]' | grep -vqE '^[-+]const (BUILD|BASE_VERSION) :='; then
                echo boot.gd
            fi
        elif ! git diff --quiet "$tag" -- "$f"; then
            echo "$f"
        fi
    done
}

# make_zip OUT FILE...: deflate zip that keeps the executable bit (no zip tool needed).
make_zip() {
    python3 -c '
import sys, zipfile
out, files = sys.argv[1], sys.argv[2:]
with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for f in files:
        z.write(f)
' "$@"
}

commit_trailer() {
    if [ -n "${COMMIT_TRAILER:-}" ]; then printf '\n\n%s' "$COMMIT_TRAILER"; fi
}

# Adds "## VERSION (date)" with the notes at the top of CHANGELOG.md.
changelog_add() {
    local version="$1"; shift
    python3 - "$version" "$@" <<'EOF'
import datetime, sys
version, notes = sys.argv[1], sys.argv[2:]
path = "CHANGELOG.md"
text = open(path, encoding="utf-8").read()
head = "## %s (%s)\n" % (version, datetime.date.today().isoformat())
if ("## %s " % version) in text:
    sys.exit(0)
block = head + "".join("- %s\n" % n for n in notes) + "\n"
marker = "\n## "
i = text.find(marker)
text = text + "\n" + block if i < 0 else text[:i + 1] + block + text[i + 1:]
open(path, "w", encoding="utf-8").write(text)
EOF
}
