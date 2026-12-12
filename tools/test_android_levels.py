#!/usr/bin/env python3
"""Validate every Android-pak level against the native core limits."""
import collections
import struct
import sys
from pathlib import Path


def main(path):
    data = Path(path).read_bytes()
    if len(data) < 156 or data[:8] != b"TOTMPK2\0":
        raise ValueError("invalid pak header")
    header = struct.unpack_from("<37I", data, 8)
    if header[0] != 5:
        raise ValueError("unsupported pak version")
    index, count = header[23:25]
    if index > len(data) or count > (len(data) - index) // 16:
        raise ValueError("level index outside pak")
    tiles = collections.Counter()
    for i in range(count):
        offset, size, w, h, _ = struct.unpack_from("<IIHHB", data, index + i * 16)
        if not 0 < w <= 64 or not 0 < h <= 128:
            raise ValueError(f"level {i + 1}: dimensions {w}x{h}")
        if offset > len(data) or size > len(data) - offset or size % 2:
            raise ValueError(f"level {i + 1}: invalid RLE bounds")
        counts = collections.Counter()
        for j in range(offset, offset + size, 2):
            run, value = data[j:j + 2]
            if not run:
                raise ValueError(f"level {i + 1}: zero RLE run")
            counts[value] += run
        if sum(counts.values()) != w * h or counts[1] != 1:
            raise ValueError(f"level {i + 1}: bad cell count or spawn")
        tiles.update(counts)
    print(f"{count} Android levels valid; {len(tiles)} distinct tile codes")


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "build/TombOfTheMask/game.pak")
