#!/usr/bin/env python3
"""Re-extract every APK/XAPK in the repository root and compare with data/.

    .venv/bin/python test/apk_versions_check.py [game.apk ...]

For each package: the level report (data/level-versions/<pkg>-<ver>.json)
and the economy (data/economy/<pkg>-<ver>.json) must equal a fresh
extraction.  A package with no checked-in JSON fails, so a newly added
version is noticed.  No APK present = nothing to check (exit 0).
"""
from __future__ import annotations

import glob
import json
import os
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "builder"))

from totm_builder import apk_manifest  # noqa: E402
from totm_builder.totm import economy, level_versions  # noqa: E402


def _same(fresh: str, kept: str) -> str | None:
    if not os.path.isfile(kept):
        return f"missing {os.path.relpath(kept, ROOT)}"
    with open(fresh) as a, open(kept) as b:
        return None if json.load(a) == json.load(b) else f"{os.path.relpath(kept, ROOT)} differs"


def check(apk: str) -> list[str]:
    info = apk_manifest.package_info(apk)
    tag = f"{info.get('package')}-{info.get('versionName')}"
    errors = []
    with tempfile.TemporaryDirectory() as td:
        if level_versions.main(["level_versions", apk, td]) != 0:
            errors.append(f"{tag}: level report failed")
        else:
            err = _same(os.path.join(td, f"{tag}.json"),
                        os.path.join(ROOT, "data", "level-versions", f"{tag}.json"))
            if err:
                errors.append(f"{tag}: {err}")
        eco = os.path.join(td, "economy.json")
        if economy.main(["economy", apk, eco]) != 0:
            errors.append(f"{tag}: economy failed")
        else:
            err = _same(eco, os.path.join(ROOT, "data", "economy", f"{tag}.json"))
            if err:
                errors.append(f"{tag}: {err}")
    return errors


def main(argv):
    apks = argv[1:] or sorted(glob.glob(os.path.join(ROOT, "*.apk")) + glob.glob(os.path.join(ROOT, "*.xapk")))
    if not apks:
        print("apk versions: no APK/XAPK in the repository root, nothing to check")
        return 0
    errors = []
    for apk in apks:
        errors += check(apk)
    for e in errors:
        print(f"FAIL {e}", file=sys.stderr)
    print(f"apk versions: {len(apks)} packages, {len(errors)} failures")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
