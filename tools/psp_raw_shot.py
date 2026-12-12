#!/usr/bin/env python3
"""Convert the boot test build's host0:/shot_*.raw frame dumps to PNG.

    python3 tools/psp_raw_shot.py build/shot_arcade.raw out.png

Format: int32 PSP pixel format (3 = RGBA8888, 0 = 565, 1 = 5551, 2 = 4444),
then 272 rows of 480 pixels."""
import struct
import sys
from PIL import Image

data = open(sys.argv[1], 'rb').read()
fmt = struct.unpack('<i', data[:4])[0]
px = data[4:]
if fmt == 3:
    im = Image.frombytes('RGBA', (480, 272), px[:480 * 272 * 4]).convert('RGB')
else:
    im = Image.new('RGB', (480, 272))
    out = []
    for i in range(480 * 272):
        v = px[2 * i] | px[2 * i + 1] << 8
        if fmt == 0:
            out.append(((v & 31) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v >> 11 & 31) * 255 // 31))
        elif fmt == 1:
            out.append(((v & 31) * 255 // 31, (v >> 5 & 31) * 255 // 31, (v >> 10 & 31) * 255 // 31))
        else:
            out.append(((v & 15) * 17, (v >> 4 & 15) * 17, (v >> 8 & 15) * 17))
    im.putdata(out)
im.save(sys.argv[2])
