#!/usr/bin/env python3
import struct
import sys
from pathlib import Path

pak_path = Path(sys.argv[1] if len(sys.argv) > 1 else 'build/TombOfTheMask/game.pak')
level_idx = int(sys.argv[2] if len(sys.argv) > 2 else '7')

data = pak_path.read_bytes()
header = struct.unpack_from("<37I", data, 8)
index_offset, level_count = header[23:25]

offset, size, w, h, _ = struct.unpack_from("<IIHHB", data, index_offset + level_idx * 16)

grid = []
for j in range(offset, offset + size, 2):
    run, value = data[j:j + 2]
    grid.extend([value] * run)

print(f"Level {level_idx}: {w}x{h}")
for y in range(h-1, -1, -1):
    row = grid[y*w:(y+1)*w]
    print(' '.join(f'{v:3d}' for v in row))

