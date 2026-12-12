#!/usr/bin/env python3
"""Version-independent level reading for the Tomb of the Mask family.

    python3 builder/totm_builder/level_versions.py <game.apk | game.xapk> [report_dir]

Writes <report_dir>/<package>-<version>.json (default data/level-versions/):
the version's LevelTileType table (read from its own global-metadata.dat),
how its values map onto the runtime's numbering, and an inventory of the
level cells, with every value the runtime does not know listed instead of
being guessed at.

The runtime (src/arcade/game.h T_*) uses the numbering of Tomb of the
Mask 1.15.1, CANON below.  A version whose enum gives a known name another
value is remapped by name; a name the runtime does not know, or a cell value
missing from the version's enum, is kept as is and reported (the C code
treats unknown values as empty space and draws nothing).

Used by totm_extract.py for the pak too, so every extraction goes through
the same mapping.
"""
from __future__ import annotations

import collections
import json
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import il2cpp_enums  # noqa: E402
import apk_manifest  # noqa: E402

# LevelTileType of Tomb of the Mask 1.15.1 (builder/totm_builder/il2cpp_enums.py) = the
# runtime's tile numbering.
CANON = {
    "None": 0, "Enter": 1, "Exit": 2, "Wall": 3, "Star": 4, "WallEmpty": 5, "BonusDoor": 6,
    "Ice": 7, "Spikes": 8, "MSpikes": 98, "Coin": 19, "Scull": 20, "Dot": 31, "ColorTile": 32,
    "ZoneExit": 43, "Fish": 102, "WallSwitcher": 25, "WallSwitchOn": 26, "WallSwitchOff": 27,
    **{f"PortalH{i}": 48 + i for i in range(1, 8)},
    **{f"PortalV{i}": 60 + i for i in range(1, 8)},
    "TramplinUL": 69, "TramplinUR": 68, "TramplinDL": 57, "TramplinDR": 56,
    "CannonRight": 74, "CannonLeft": 73, "CannonUp": 85, "CannonDown": 97,
    "BatRight": 76, "BatLeft": 77, "BatUp": 88, "BatDown": 89,
    "PlatformRight": 78, "PlatformLeft": 79, "PlatformUp": 90, "PlatformDown": 91,
    "BonusWall": 114, "BonusTeethRight": 113, "BonusTeethLeft": 115, "CloseBrick": 12,
    **{f"LightBall{i}": 12 + 12 * i for i in range(1, 7)},
    **{f"LightBallTrigger{i}": 11 + 12 * i for i in range(1, 7)},
    "MonkeysTrigger1": 13, "MonkeysTrigger2": 14, "MonkeysTrigger3": 15,
    **{f"SnakeEnter{i}": 68 + 12 * i for i in range(1, 7)},
    **{f"SnakeExit{i}": 69 + 12 * i for i in range(1, 7)},
    **{f"SnakeTrigger{i}": 70 + 12 * i for i in range(1, 7)},
    "PowerupCoinAddict": 145, "PowerupFreeze": 146, "PowerupMagnet": 147,
    "PowerupScoreBoost": 148, "RotationCW": 109, "RotationCCW": 110, "TimerWall": 121,
    "Player": 255,
}

# Names in CANON that the C runtime has no behaviour or art for (cells load
# as empty space).  Player is a marker, never a level cell.
RUNTIME_UNHANDLED = {"Scull", "ColorTile", "Player"}

# Level blob names seen so far: TOM "stages", Color "levels".
BLOB_NAMES = ("stages", "levels")


def parse_grid_blob(blob: bytes):
    """repeat { u8 flag; u8 w; u8 h; u8 cell[w*h] } -> ([(flag, w, h, cells)], tail)."""
    out, i = [], 0
    while i + 3 <= len(blob):
        flag, w, h = blob[i], blob[i + 1], blob[i + 2]
        n = w * h
        if w == 0 or h == 0 or i + 3 + n > len(blob):
            break
        out.append((flag, w, h, bytes(blob[i + 3:i + 3 + n])))
        i += 3 + n
    return out, len(blob) - i


def find_level_blob(text: dict):
    """(name, levels) from the TextAssets {name: bytes}.  Known names first;
    otherwise the TextAsset that parses completely into the most grids (at
    least 5) - so a renamed blob is still found."""
    for n in BLOB_NAMES:
        if text.get(n):
            levels, tail = parse_grid_blob(text[n])
            if levels:
                if tail:
                    print(f"    ! {n}: {tail} trailing bytes not parsed", file=sys.stderr)
                return n, levels
    best = (None, [])
    for n, b in text.items():
        if n == "sections" or len(b) < 64:
            continue
        levels, tail = parse_grid_blob(b)
        if not tail and len(levels) >= 5 and len(levels) > len(best[1]):
            best = (n, levels)
    return best


def tile_table(pkg: str):
    """(metadata version, [(name, value)]) of the package's LevelTileType,
    or (None, []) when the package has no readable metadata."""
    try:
        meta = il2cpp_enums.load_metadata(pkg)
    except SystemExit:
        return None, []
    return il2cpp_enums.metadata_version(meta), il2cpp_enums.read_enum(meta, "LevelTileType")


def remap_for(enum):
    """{version value: runtime value} for names whose numbering differs."""
    m = {}
    for name, v in enum:
        c = CANON.get(name)
        if c is not None and c != v:
            m[v] = c
    return m


def apply_remap(levels, remap):
    if not remap:
        return levels
    t = bytes(remap.get(i, i) for i in range(256))
    return [(f, w, h, c.translate(t)) for f, w, h, c in levels]


def inventory(levels, enum, remap):
    by_val = {v: n for n, v in enum}
    canon_name = {v: n for n, v in CANON.items()}
    cells, used_in = collections.Counter(), collections.Counter()
    for _f, _w, _h, c in levels:
        cnt = collections.Counter(c)
        cells.update(cnt)
        used_in.update(cnt.keys())
    tiles, unknown, unhandled = [], [], []
    for v in sorted(cells):
        name = by_val.get(v) if enum else canon_name.get(v)
        rv = remap.get(v, v)
        row = {"value": v, "name": name, "runtime_value": rv, "cells": cells[v], "levels": used_in[v]}
        tiles.append(row)
        if name is None or name not in CANON:
            unknown.append(row)
        elif name in RUNTIME_UNHANDLED:
            unhandled.append(row)
    sizes = [(w, h) for _f, w, h, _c in levels]
    return {
        "levels": len(levels),
        "flags": dict(collections.Counter(f for f, *_ in levels)),
        "max_w": max((w for w, _ in sizes), default=0),
        "max_h": max((h for _, h in sizes), default=0),
        "max_cells": max((w * h for w, h in sizes), default=0),
        "tiles": tiles,
        "unknown": unknown,
        "runtime_unhandled": unhandled,
    }


def version_report(pkg: str, blob_name: str, levels, enum, meta_ver):
    info = apk_manifest.package_info(pkg) if os.path.isfile(pkg) else {}
    remap = remap_for(enum)
    rep = {
        "source": os.path.basename(pkg),
        **info,
        "metadata_version": meta_ver,
        "level_blob": blob_name,
        "enum_LevelTileType": dict(enum),
        "enum_names_not_in_runtime": [n for n, _ in enum if n not in CANON],
        "remap_to_runtime": {str(k): v for k, v in sorted(remap.items())},
        **inventory(levels, enum, remap),
    }
    return rep, remap


def write_report(rep: dict, out_dir: str) -> str:
    os.makedirs(out_dir, exist_ok=True)
    tag = f"{rep.get('package') or 'unknown'}-{rep.get('versionName') or 'unknown'}"
    path = os.path.join(out_dir, tag + ".json")
    with open(path, "w") as f:
        json.dump(rep, f, indent=1)
        f.write("\n")
    return path


def summary(rep: dict) -> str:
    s = (f"{rep.get('package')} {rep.get('versionName')}: {rep['levels']} levels "
         f"(blob '{rep['level_blob']}', metadata v{rep['metadata_version']}, "
         f"largest {rep['max_w']}x{rep['max_h']} / {rep['max_cells']} cells), "
         f"{len(rep['tiles'])} tile values, remapped {len(rep['remap_to_runtime'])}")
    for k, label in (("unknown", "UNKNOWN"), ("runtime_unhandled", "no runtime support")):
        for r in rep[k]:
            s += f"\n    {label}: value {r['value']} ({r['name']}) {r['cells']} cells in {r['levels']} levels"
    return s


def main(argv):
    if len(argv) not in (2, 3):
        print(__doc__)
        return 2
    import totm_extract
    pkg = argv[1]
    text = totm_extract.text_assets(pkg)
    blob_name, levels = find_level_blob(text)
    if not levels:
        print(f"{pkg}: no level blob found", file=sys.stderr)
        return 1
    meta_ver, enum = tile_table(pkg)
    rep, _ = version_report(pkg, blob_name, levels, enum, meta_ver)
    path = write_report(rep, argv[2] if len(argv) == 3 else "data/level-versions")
    print(summary(rep))
    print(f"[+] {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
