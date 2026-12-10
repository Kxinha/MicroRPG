#!/usr/bin/env bash
# Publishes a CODE UPDATE: no release, no executables. Every MicroRPG copy sees
# it on GitHub/GitLab, asks for it in the menu and installs it in a second.
#
#   tools/publish-update.sh 4.1.1 "Shorter boss intro" "Fixed the door key on AZERTY"
#
#   --dry-run    build the pack and the manifest, no commit, no push
#   --no-tests   skip tests/test_world.gd and tests/test_updater.gd
#
# Steps: checks -> tests -> export update/MicroRPG-<version>.zip (text scripts)
# -> update/manifest.json -> CHANGELOG.md -> commit -> push main to GitHub and
# GitLab -> wait until both raw URLs serve the new manifest.
#
# Refuses when boot.gd, project.godot or export_presets.cfg changed since the
# last release, or when the Godot version differs: those live inside the
# executable, so they need tools/release.sh --new-build instead.
source "$(dirname "$0")/common.sh"

DRY=0; TESTS=1; ARGS=()
for a in "$@"; do
    case "$a" in
        --dry-run) DRY=1 ;;
        --no-tests) TESTS=0 ;;
        -h|--help) sed -n '2,17p' "$0"; exit 0 ;;
        *) ARGS+=("$a") ;;
    esac
done
[ "${#ARGS[@]}" -ge 2 ] || die "usage: tools/publish-update.sh VERSION \"note\" [\"note\" ...]"
VERSION="${ARGS[0]#v}"; NOTES=("${ARGS[@]:1}")

check_engine
CURRENT="$(manifest_get version)"
RELEASE="$(manifest_get release.version)"
[[ "$VERSION" =~ ^[0-9]+(\.[0-9]+)*$ ]] || die "version must look like 4.1.1"
version_gt "$VERSION" "$CURRENT" || die "$VERSION is not newer than the published $CURRENT"
[ "$(git branch --show-current)" = main ] || die "publish from the main branch"

changed="$(frozen_changes "v$RELEASE")"
[ -z "$changed" ] || die "changed since v$RELEASE and baked into the executable: $(echo $changed). Use tools/release.sh with --new-build."
engine="$(manifest_get release.engine)"
[ -z "$engine" ] || [ "$engine" = "$ENGINE_WANTED" ] || die "release v$RELEASE was built with Godot $engine; a new engine needs tools/release.sh --new-build"

[ "$TESTS" = 1 ] && run_tests

msg "exporting the code pack"
PACK="$(export_pack "$VERSION")"
python3 tools/manifest.py pack "$VERSION" "$PACK" "${NOTES[@]}"
python3 tools/manifest.py check || die "manifest check failed"
msg "  $PACK ($(stat -c %s "$PACK") bytes)"

if [ "$DRY" = 1 ]; then
    msg "dry run: update/ is ready, nothing committed"
    exit 0
fi

changelog_add "$VERSION" "${NOTES[@]}"
body="$(printf -- '- %s\n' "${NOTES[@]}")"
git add -A
git commit -q -m "MicroRPG $VERSION: ${NOTES[0]}" -m "Code update (no new executable).

$body$(commit_trailer)"
msg "pushing main to GitHub and GitLab"
git push -q origin main
git push -q gitlab main

# The raw CDNs can lag a little; the game also checks both forges.
for url in "https://raw.githubusercontent.com/Kxinha/MicroRPG/main/update/manifest.json" \
           "https://gitlab.com/kxinha/MicroRPG/-/raw/main/update/manifest.json"; do
    ok=0
    for _ in $(seq 1 30); do
        got="$(curl -fsSL "$url?t=$(date +%s%N)" 2>/dev/null | python3 -c 'import json,sys; print(json.load(sys.stdin)["version"])' 2>/dev/null || true)"
        if [ "$got" = "$VERSION" ]; then ok=1; break; fi
        sleep 10
    done
    if [ "$ok" = 1 ]; then msg "  live: $url"; else warn "  still old after 5 min: $url"; fi
done
msg "MicroRPG $VERSION published. Players get it from the menu."
