#!/usr/bin/env python3
"""Writes and checks update/manifest.json, the file every MicroRPG copy reads
from GitHub and GitLab to find updates (format: docs/UPDATES.md).

  manifest.py pack VERSION ZIP [NOTE ...]
      code update: new version, pack file + sha256 + size, notes, date.
      The release section and min_build are kept.

  manifest.py release VERSION BUILD MIN_BUILD DIST_DIR ENGINE
      full release: release version, build, engine, every file in DIST_DIR
      (except SHA256SUMS) with its sha256 and size, and min_build.

  manifest.py check [ROOT]
      validates the manifest the same way the game does and checks that the
      pack it names exists in update/ with the right sha256. Exit 1 on error.

  manifest.py get KEY
      prints one value (version, min_build, release.version, release.engine).
"""
import datetime
import hashlib
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PATH = os.path.join(ROOT, "update", "manifest.json")
VERSION_RE = re.compile(r"^\d+(\.\d+)*$")
SHA_RE = re.compile(r"^[0-9a-f]{64}$")


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def load(path=PATH):
    if not os.path.exists(path):
        return {}
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def save(m):
    order = ["version", "min_build", "date", "notes", "pack", "release"]
    out = {k: m[k] for k in order if k in m}
    out.update({k: v for k, v in m.items() if k not in out})
    tmp = PATH + ".tmp"
    with open(tmp, "w", encoding="utf-8") as f:
        json.dump(out, f, indent=2, ensure_ascii=False)
        f.write("\n")
    os.replace(tmp, PATH)


def safe_name(n):
    return isinstance(n, str) and n and "/" not in n and "\\" not in n and ".." not in n


def problems(m, root=ROOT):
    """Same rules as Updater.valid_manifest(), plus the pack file itself."""
    errs = []
    if not isinstance(m.get("version"), str) or not VERSION_RE.match(m["version"]):
        errs.append("version must look like 4.1.0")
    if not isinstance(m.get("min_build"), int):
        errs.append("min_build must be a number")
    p = m.get("pack")
    if not isinstance(p, dict) or not safe_name(p.get("file")) or not SHA_RE.match(str(p.get("sha256", ""))):
        errs.append("pack needs file and sha256")
    else:
        f = os.path.join(root, "update", p["file"])
        if not os.path.exists(f):
            errs.append("missing pack file update/" + p["file"])
        elif sha256(f) != p["sha256"]:
            errs.append("sha256 of update/%s does not match" % p["file"])
        elif os.path.getsize(f) != p.get("size"):
            errs.append("size of update/%s does not match" % p["file"])
    r = m.get("release")
    if not isinstance(r, dict) or not isinstance(r.get("version"), str) or not VERSION_RE.match(r["version"]):
        errs.append("release needs a version")
    elif not isinstance(r.get("assets"), dict) or not r["assets"]:
        errs.append("release needs assets")
    else:
        for name, sha in r["assets"].items():
            if not safe_name(name) or not SHA_RE.match(str(sha)):
                errs.append("bad release asset " + repr(name))
    if not isinstance(m.get("notes", []), list):
        errs.append("notes must be a list")
    return errs


def main(argv):
    if len(argv) < 2:
        sys.exit(__doc__)
    cmd = argv[1]
    m = load()
    today = datetime.date.today().isoformat()
    if cmd == "pack" and len(argv) >= 4:
        version, zpath = argv[2], argv[3]
        if not VERSION_RE.match(version):
            sys.exit("bad version " + version)
        m["version"] = version
        m.setdefault("min_build", 1)
        m["date"] = today
        m["notes"] = argv[4:]
        m["pack"] = {"file": os.path.basename(zpath), "sha256": sha256(zpath), "size": os.path.getsize(zpath)}
        save(m)
    elif cmd == "release" and len(argv) == 7:
        version, build, min_build, dist, engine = argv[2], int(argv[3]), int(argv[4]), argv[5], argv[6]
        assets, sizes = {}, {}
        for name in sorted(os.listdir(dist)):
            full = os.path.join(dist, name)
            if name == "SHA256SUMS" or not os.path.isfile(full):
                continue
            assets[name] = sha256(full)
            sizes[name] = os.path.getsize(full)
        m["min_build"] = min_build
        m["release"] = {"version": version, "build": build, "engine": engine, "date": today,
                        "assets": assets, "sizes": sizes}
        save(m)
    elif cmd == "check":
        root = argv[2] if len(argv) > 2 else ROOT
        errs = problems(load(os.path.join(root, "update", "manifest.json")), root)
        for e in errs:
            print("manifest: " + e, file=sys.stderr)
        sys.exit(1 if errs else 0)
    elif cmd == "get" and len(argv) == 3:
        v = m
        for part in argv[2].split("."):
            v = v.get(part, "") if isinstance(v, dict) else ""
        print(v)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv)
