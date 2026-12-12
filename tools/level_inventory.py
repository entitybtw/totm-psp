#!/usr/bin/env python3
"""Count raw cell IDs in an extracted v5 pak, without guessing their meaning.

Usage: python3 tools/level_inventory.py build/TombOfTheMask/game.pak
"""
import collections
import struct
import sys
from pathlib import Path


def inventory(path):
    data = Path(path).read_bytes()
    if len(data) < 156 or data[:8] != b'TOTMPK2\0':
        raise ValueError('not a supported pak')
    h = struct.unpack_from('<37I', data, 8)
    if h[0] != 5:
        raise ValueError('unsupported pak version')
    index, count = h[23], h[24]
    if index > len(data) or count > (len(data) - index) // 16:
        raise ValueError('level index outside pak')
    cells, levels = collections.Counter(), collections.Counter()
    for i in range(count):
        offset, size, width, height, _ = struct.unpack_from('<IIHHB', data, index + i * 16)
        if offset > len(data) or size > len(data) - offset or size % 2:
            raise ValueError(f'level {i + 1}: invalid RLE bounds')
        counts = collections.Counter()
        for at in range(offset, offset + size, 2):
            run, value = data[at:at + 2]
            if not run:
                raise ValueError(f'level {i + 1}: zero-length run')
            counts[value] += run
        if sum(counts.values()) != width * height:
            raise ValueError(f'level {i + 1}: cell count mismatch')
        cells.update(counts)
        levels.update(counts.keys())
    return count, cells, levels


if __name__ == '__main__':
    count, cells, levels = inventory(sys.argv[1])
    print(f'{count} levels, {sum(cells.values())} cells')
    print('ID   cells  levels')
    for value in sorted(cells):
        print(f'{value:3} {cells[value]:7} {levels[value]:7}')
