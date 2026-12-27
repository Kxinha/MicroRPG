#!/usr/bin/env bash
# Copyright (C) 2026 Kxinha. This credit must be kept, see the end of LICENSE.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Publish an in-game update of MicroRPG 7, with NO release: the four game zips and update/manifest.json
# go on the main branch of GitHub and GitLab (and on v7, the branch copies up to 7.3.11 read), and every copy of 7.3.0 or newer finds them at its next
# start (the menu then offers only Update and Quit). Releases are only for a new install base.
#   tools/publish-update.sh VERSION "what changed for the player" ["more" ...]
# Commit the code first: the tree must be clean. VERSION must already be in CMakeLists.txt and net.h.
set -euo pipefail
SRC="$(cd "$(dirname "$0")/.." && pwd)"
[ $# -ge 2 ] || { echo "usage: tools/publish-update.sh VERSION \"note\" [\"note\" ...]" >&2; exit 1; }
VERSION="$1"; shift
BASE="${MRPG7_BUILD:-/mnt/Samsung980Pro/ArchLinux/DESENVOLVIMENTO/microrpg7}"
DIST="$BASE/dist"
cd "$SRC"

CMAKE_VERSION="$(sed -n 's/^project(MicroRPG7 VERSION \([0-9.]*\).*/\1/p' CMakeLists.txt)"
NET_VERSION="$(sed -n 's/.*MRPG_VERSION = "\([0-9.]*\)".*/\1/p' src/core/net.h)"
if [ "$VERSION" != "$CMAKE_VERSION" ] || [ "$VERSION" != "$NET_VERSION" ]; then
  echo "version $VERSION differs from CMakeLists.txt ($CMAKE_VERSION) or src/core/net.h ($NET_VERSION)" >&2; exit 1
fi
[ "$(git rev-parse --abbrev-ref HEAD)" = main ] || { echo "not on main (v7 is pushed from main)" >&2; exit 1; }
[ -z "$(git status --porcelain)" ] || { echo "commit the code first, the tree is not clean" >&2; git status --short >&2; exit 1; }

echo "==> checks"
./run.sh check
echo "==> packages"
tools/package.sh "$VERSION"

echo "==> update/ for $VERSION"
mkdir -p update
git rm -q --ignore-unmatch 'update/MicroRPG-*.zip'
rm -f update/MicroRPG-*.zip
declare -A PLAT=([windows]="windows-x86_64" [windows32]="windows-x86_32" [linux]="linux-x86_64" [linux32]="linux-x86_32")
for p in "${!PLAT[@]}"; do cp "$DIST/MicroRPG-$VERSION-${PLAT[$p]}.zip" update/; done
python3 -I - "$VERSION" "$(date -u +%F)" update "$@" > update/manifest.json.tmp <<'PY'
import hashlib, json, os, sys
v, date, d, notes = sys.argv[1], sys.argv[2], sys.argv[3], sys.argv[4:]
plat = {"windows": "windows-x86_64", "windows32": "windows-x86_32", "linux": "linux-x86_64", "linux32": "linux-x86_32"}
files = {}
for k, suffix in plat.items():
    name = "MicroRPG-%s-%s.zip" % (v, suffix)
    data = open(os.path.join(d, name), "rb").read()
    files[k] = {"file": name, "sha256": hashlib.sha256(data).hexdigest(), "size": len(data)}
print(json.dumps({"version": v, "date": date, "notes": notes, "files": files}, indent=2))
PY
mv update/manifest.json.tmp update/manifest.json
git add update
git commit -q -m "MicroRPG $VERSION update: $1" -m "Published as an in-game update (update/manifest.json), no release."

echo "==> push main (and the v7 mirror read by copies up to 7.3.11) to GitHub and GitLab"
git push -q origin main:main main:v7
git push -q gitlab main:main main:v7

echo "==> the forges serve it"
for url in "https://raw.githubusercontent.com/Kxinha/MicroRPG/main/update/manifest.json" \
           "https://gitlab.com/kxinha/MicroRPG/-/raw/main/update/manifest.json" \
           "https://raw.githubusercontent.com/Kxinha/MicroRPG/v7/update/manifest.json" \
           "https://gitlab.com/kxinha/MicroRPG/-/raw/v7/update/manifest.json"; do
  for i in $(seq 1 30); do
    if curl -fsSL -H 'Cache-Control: no-cache' "$url?t=$(date +%s)" 2>/dev/null | grep -q "\"version\": \"$VERSION\""; then
      echo "ok $url"; break
    fi
    [ "$i" = 30 ] && { echo "still old after 5 minutes: $url" >&2; exit 1; }
    sleep 10
  done
done
echo "==> MicroRPG $VERSION published as an update"
