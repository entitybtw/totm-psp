#!/usr/bin/env python3
"""Check that a pak's levels are exactly the levels of an APK.

    PYTHONPATH=builder .venv/bin/python tools/check_pak_levels.py <game.pak> <game.apk | game.xapk>

Decodes every level of the pak (RLE, v5 index) and compares flag, size and
every cell with the APK's level TextAsset (stages / levels), after the same
LevelTileType remap totm/extract.py applies.  Exit 0 when identical, 1 with
the differing level numbers otherwise.
"""
import sys

from totm_builder.totm import level_versions
from totm_builder.totm.pak import read_levels
from totm_builder.totm.unity import text_assets


def apk_levels(pkg):
    name, levels = level_versions.find_level_blob(text_assets(pkg))
    _, enum = level_versions.tile_table(pkg)
    return name, level_versions.apply_remap(levels, level_versions.remap_for(enum))


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    a = read_levels(open(argv[1], "rb").read())
    name, b = apk_levels(argv[2])
    bad = [i + 1 for i in range(max(len(a), len(b)))
           if i >= len(a) or i >= len(b) or a[i] != b[i]]
    print(f"pak {len(a)} levels, apk '{name}' {len(b)} levels, {len(bad)} differ")
    if bad:
        print("differ:", " ".join(map(str, bad[:60])) + (" ..." if len(bad) > 60 else ""))
        return 1
    print("IDENTICAL")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
