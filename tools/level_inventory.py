#!/usr/bin/env python3
"""Count raw cell IDs in an extracted pak, without guessing their meaning.

    PYTHONPATH=builder python3 tools/level_inventory.py build/TombOfTheMask/game.pak
"""
import collections
import sys
from pathlib import Path

from totm_builder.totm.pak import read_levels


def inventory(path):
    levels = read_levels(Path(path).read_bytes())
    cells, in_levels = collections.Counter(), collections.Counter()
    for _, _, _, c in levels:
        counts = collections.Counter(c)
        cells.update(counts)
        in_levels.update(counts.keys())
    return len(levels), cells, in_levels


if __name__ == '__main__':
    count, cells, levels = inventory(sys.argv[1])
    print(f'{count} levels, {sum(cells.values())} cells')
    print('ID   cells  levels')
    for value in sorted(cells):
        print(f'{value:3} {cells[value]:7} {levels[value]:7}')
