#!/usr/bin/env python3
"""Print one level of a pak as a grid of cell IDs, top row first.

    PYTHONPATH=builder python3 tools/extract_level.py [game.pak] [index]
"""
import sys
from pathlib import Path

from totm_builder.totm.pak import read_levels

pak_path = Path(sys.argv[1] if len(sys.argv) > 1 else 'build/TombOfTheMask/game.pak')
level_idx = int(sys.argv[2] if len(sys.argv) > 2 else '7')

_, w, h, grid = read_levels(pak_path.read_bytes())[level_idx]
print(f"Level {level_idx}: {w}x{h}")
for y in range(h - 1, -1, -1):
    print(' '.join(f'{v:3d}' for v in grid[y * w:(y + 1) * w]))
