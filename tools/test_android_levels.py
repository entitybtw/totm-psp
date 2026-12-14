#!/usr/bin/env python3
"""Validate every level of a pak against the native core limits.

    PYTHONPATH=builder python3 tools/test_android_levels.py [game.pak]
"""
import collections
import sys
from pathlib import Path

from totm_builder.totm.pak import read_levels


def main(path):
    levels = read_levels(Path(path).read_bytes())
    tiles = collections.Counter()
    for i, (_, w, h, cells) in enumerate(levels):
        if not 0 < w <= 64 or not 0 < h <= 128:
            raise ValueError(f"level {i + 1}: dimensions {w}x{h}")
        counts = collections.Counter(cells)
        if counts[1] != 1:
            raise ValueError(f"level {i + 1}: {counts[1]} spawns")
        tiles.update(counts)
    print(f"{len(levels)} Android levels valid; {len(tiles)} distinct tile codes")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "build/TombOfTheMask/game.pak")
