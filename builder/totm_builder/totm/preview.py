"""
totm/preview.py -- a PNG of a level drawn the way the runtime will draw it.
"""

from __future__ import annotations

from PIL import Image

from .levels import PICKUPS, T_ENTER, T_EXIT, T_STAR, WALL_LOOK

# --------------------------------------------------------------------------
# preview: draw a level the way the runtime will
# --------------------------------------------------------------------------
COL575 = [0xD01F, 0x601F, 0xE001, 0x0358, 0xCBA0, 0xD807, 0x5BC0, 0x4A34,
          0x8159, 0x7AE5, 0x1412, 0x9185, 0x0505,
          0xD01A, 0x381F, 0xE120, 0x04DF, 0xB280, 0xB007, 0x52C0, 0x4334,
          0x5138, 0x7224, 0x0BB1, 0x7142, 0x050A]


def c5551(v):
    return (((v >> 11) & 31) * 255 // 31,
            ((v >> 5) & 63) * 255 // 63,
            (v & 31) * 255 // 31)


def tint(im: Image.Image, col):
    out = im.copy()
    px = out.load()
    for y in range(out.height):
        for x in range(out.width):
            r, g, b, a = px[x, y]
            if a < 128:
                px[x, y] = (0, 0, 0, 0)
            elif r + g + b > 320:
                px[x, y] = (col[0], col[1], col[2], 255)
            else:
                px[x, y] = (0, 0, 0, 255)
    return out


def preview(A, wall, objs, levels, stage, path, zoom=2):
    flag, W, H, cells = levels[stage]
    TS = 12 * zoom
    img = Image.new("RGB", (W * TS, H * TS), (0, 0, 0))
    ci = (stage // 5) % 13
    style = (stage // 10) % 5
    main_c = c5551(COL575[ci])

    def wallish(x, y):
        if not (0 <= x < W and 0 <= y < H):
            return True
        return cells[y * W + x] in WALL_LOOK

    qd = [(-1, 1), (1, 1), (-1, -1), (1, -1)]
    for y in range(H):
        for x in range(W):
            if cells[y * W + x] not in WALL_LOOK:
                continue
            sy = (H - 1 - y) * TS
            for q, (hx, vy) in enumerate(qd):
                h = wallish(x + hx, y)
                v = wallish(x, y + vy)
                d = wallish(x + hx, y + vy)
                if not h and not v:
                    part = q
                elif h and v and not d:
                    part = 4 + q
                elif not h and v:
                    part = 9 if hx < 0 else 10
                elif h and not v:
                    part = 8 if vy > 0 else 11
                else:
                    continue
                first, count = wall[style][part]
                if not count:
                    continue
                sx, sy2, sw, sh = A.rects[first]
                art = A.img.crop((sx, sy2, sx + sw, sy2 + sh))
                art = tint(art, main_c).resize((TS // 2, TS // 2),
                                               Image.NEAREST)
                img.paste(art, (x * TS + (q & 1) * (TS // 2),
                                sy + (q >> 1) * (TS // 2)), art)

    def obj(idx, col):
        first, count = objs[idx]
        if not count:
            return None
        sx, sy, sw, sh = A.rects[first]
        art = A.img.crop((sx, sy, sx + sw, sy + sh))
        return tint(art, col).resize((TS, TS), Image.NEAREST)

    dot = obj(0, (255, 208, 0))
    star = obj(2, (255, 246, 0)) or dot
    exit_ = obj(3, (255, 246, 0)) or dot

    for y in range(H):
        for x in range(W):
            v = cells[y * W + x]
            sy = (H - 1 - y) * TS
            a = None
            if v in PICKUPS:
                a = dot
            elif v == T_STAR:
                a = star
            elif v == T_EXIT:
                a = exit_
            elif v == T_ENTER:
                a = dot
            if a is not None:
                img.paste(a, (x * TS + (TS - a.width) // 2,
                              sy + (TS - a.height) // 2), a)

    img.save(path)
