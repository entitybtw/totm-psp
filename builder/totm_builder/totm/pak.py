"""
totm/pak.py -- the pak layout (src/common/pak.h) and the packer that writes
one game's game.pak.
"""

from __future__ import annotations

import os
import struct

from PIL import Image

from .levels import collision_of
from .sprites import (MSPIKE_PARTS, OBJ_ROLES, SECRET_PARTS, SPIKE_PARTS,
                      UI_ROLES, WALL_PARTS, family)

# --------------------------------------------------------------------------
# pak layout -- keep in sync with src/common/pak.h
# --------------------------------------------------------------------------
PAK_MAGIC = b"TOTMPK2\0"
PAK_VERSION = 5

PAK_HDR = 160         # header is padded to a 16-byte boundary
PAK_RECT = 8          # u16 x, y, w, h
PAK_PAIR = 4          # u16 first, count
PAK_GLYPH = 16        # u32 cp; u16 x,y,w,h; i8 ox; u8 oy; u8 adv; u8 pad

GAME_TOM = 1
GAME_COLOR = 2

TILE_PX = 24          # screen size of one tile: 20 x 11 tiles on a PSP

# Sprites are packed at 2x their 6x6 texel size, so a quarter is exactly half a
# 24px tile -- no rounding, no seams.
SS = 2

ATLAS_W = 512
ATLAS_H = 512


# --------------------------------------------------------------------------
# atlas packing
# --------------------------------------------------------------------------
class Atlas:
    """A 512x512 RGBA sheet plus a table of texel rects."""

    def __init__(self):
        self.img = Image.new("RGBA", (ATLAS_W, ATLAS_H), (0, 0, 0, 0))
        self.rects = []          # (x, y, w, h) in texels
        self.x = 0
        self.y = 0
        self.row_h = 0

    def add(self, im: Image.Image, scale: int = SS) -> int:
        w, h = im.width * scale, im.height * scale
        if self.x + w > ATLAS_W:
            self.x = 0
            self.y += self.row_h + 1
            self.row_h = 0
        if self.y + h > ATLAS_H:
            raise SystemExit(f"atlas overflow adding {im.width}x{im.height}")
        big = im.resize((w, h), Image.NEAREST)
        slot = len(self.rects)
        self.rects.append((self.x, self.y, w, h))
        self.x += w + 1
        self.row_h = max(self.row_h, h)
        # composite straight into the destination image
        self.img.paste(big, (self.x - w - 1, self.y), big)
        return slot

    def add_family(self, frames, scale: int = SS):
        """Add consecutive frames; returns (first_slot, count)."""
        if not frames:
            return 0, 0
        first = len(self.rects)
        for f in frames:
            self.add(f, scale)
        return first, len(frames)


# --------------------------------------------------------------------------
# build one game's pak
# --------------------------------------------------------------------------
def build_game(levels, tiles, objects, player_anims, game_id, name, out_path,
               goal, font=None, ui_sprites=None):
    A = Atlas()

    # --- wall styles: the 5 numbered sets, then the secret set ------------
    wall = []          # wall[style][part] = (first, count)
    for style in range(1, 6):
        wall.append([A.add_family(family(tiles, [f"{style}_{p}"]))
                     for p in WALL_PARTS])
    wall.append([A.add_family(family(tiles, [n])) for n in SECRET_PARTS])

    spikes = [A.add_family(family(tiles, [n])) for n in SPIKE_PARTS]
    mspikes = [A.add_family(family(tiles, [n])) for n in MSPIKE_PARTS]

    # --- objects ---------------------------------------------------------
    objs = []
    for role, bases in OBJ_ROLES:
        objs.append(A.add_family(family(objects, bases)))

    # --- player ----------------------------------------------------------
    order = ["idle", "run", "flight", "arrive", "long_jump"]
    pfirst, pcount, pcounts = 0, 0, {}
    allframes = []
    for anim in order:
        fr = player_anims.get(anim, [])
        pcounts[anim] = len(fr)
        allframes += fr
    if allframes:
        pfirst, pcount = A.add_family(allframes)
        pfw, pfh = allframes[0].width, allframes[0].height
    else:
        # never leave the header pointing at nothing: a 12x12 placeholder
        pfirst, pcount = A.add_family(
            [Image.new("RGBA", (12, 12), (255, 255, 255, 255))])
        pfw = pfh = 12
        pcounts = {k: 0 for k in order}
        pcounts["idle"] = 1

    # --- the menus' chrome: the game's own logo, stars, lock, buttons ------
    ui = []
    for role, bases, animated in UI_ROLES:
        frames = family(ui_sprites or {}, bases, max_side=512)
        ui.append(A.add_family(frames if animated else frames[:1],
                               scale=1 if role.startswith("mask_") else SS))

    atlas_raw = A.img.tobytes()
    nrect = len(A.rects)

    # --- offsets ---------------------------------------------------------
    off_cellmap = PAK_HDR
    off_rects = off_cellmap + 256
    off_wall = off_rects + nrect * PAK_RECT
    off_spikes = off_wall + len(wall) * 12 * PAK_PAIR
    off_mspikes = off_spikes + 8 * PAK_PAIR
    off_objs = off_mspikes + 8 * PAK_PAIR
    off_ui = off_objs + len(objs) * PAK_PAIR
    off_atlas = off_ui + len(ui) * PAK_PAIR
    off_index = off_atlas + len(atlas_raw)

    lv_index = bytearray()
    lv_blob = bytearray()
    for flag, w, h, cells in levels:
        enc = rle_encode(cells)
        lv_index += struct.pack("<IIHHB3x", 0, len(enc), w, h, flag)
        lv_blob += enc

    # The index must point at absolute file offsets, and the index itself comes
    # before the streams: recompute now that its size is known.
    off_levels = off_index + len(lv_index)
    lv_index = bytearray()
    lv_blob = bytearray()
    for flag, w, h, cells in levels:
        enc = rle_encode(cells)
        lv_index += struct.pack("<IIHHB3x", off_levels + len(lv_blob),
                                len(enc), w, h, flag)
        lv_blob += enc

    # --- the font, after the levels --------------------------------------
    off_font = off_levels + len(lv_blob)
    glyphs = []
    font_raw = b""
    font_w = font_h = 0
    ascent = cap = line = 0
    if font:
        fatlas, glyphs, (ascent, cap, line) = font
        font_w, font_h = fatlas.size
        font_raw = fatlas.tobytes()
    off_font_atlas = off_font + len(glyphs) * PAK_GLYPH

    total = off_font_atlas + len(font_raw)
    buf = bytearray(total)
    struct.pack_into(
        "<8s37I",
        buf, 0,
        PAK_MAGIC, PAK_VERSION, game_id, TILE_PX, ATLAS_W, ATLAS_H,
        off_cellmap, off_rects, nrect,
        off_wall, len(wall), off_spikes, off_mspikes,
        off_objs, len(objs),
        off_atlas,
        pfirst, pcounts["idle"], pcounts["run"], pcounts["flight"],
        pcounts["arrive"], pcounts["long_jump"],
        pfw, pfh,
        off_index, len(levels), off_levels,
        goal,
        off_font, len(glyphs), off_font_atlas, font_w, font_h,
        ascent, cap, line,
        off_ui, len(ui))

    buf[off_cellmap:off_cellmap + 256] = bytes(collision_of(v)
                                               for v in range(256))

    for i, (x, y, w, h) in enumerate(A.rects):
        struct.pack_into("<HHHH", buf, off_rects + i * PAK_RECT, x, y, w, h)

    def put_pairs(at, pairs):
        for i, (first, count) in enumerate(pairs):
            struct.pack_into("<HH", buf, at + i * PAK_PAIR, first, count)

    put_pairs(off_wall, [p for row in wall for p in row])
    put_pairs(off_spikes, spikes)
    put_pairs(off_mspikes, mspikes)
    put_pairs(off_objs, objs)
    put_pairs(off_ui, ui)

    buf[off_atlas:off_atlas + len(atlas_raw)] = atlas_raw
    buf[off_index:off_index + len(lv_index)] = lv_index
    buf[off_levels:off_levels + len(lv_blob)] = lv_blob

    for i, (cp, gx, gy, gw, gh, ox, oy, adv) in enumerate(glyphs):
        struct.pack_into("<IHHHH", buf, off_font + i * PAK_GLYPH,
                         cp, gx, gy, gw, gh)
        struct.pack_into("<bBBb", buf, off_font + i * PAK_GLYPH + 12,
                         ox, oy, adv, 0)
    if font_raw:
        buf[off_font_atlas:off_font_atlas + len(font_raw)] = font_raw

    os.makedirs(os.path.dirname(out_path), exist_ok=True)
    with open(out_path, "wb") as f:
        f.write(buf)

    return A, wall, spikes, mspikes, objs, {
        "pak": out_path, "bytes": total, "levels": len(levels),
        "sprites": nrect, "player_frames": pcount,
        "player_anims": pcounts, "glyphs": len(glyphs),
    }


def rle_encode(cells: bytes) -> bytes:
    out = bytearray()
    i, n = 0, len(cells)
    while i < n:
        v = cells[i]
        run = 1
        while i + run < n and cells[i + run] == v and run < 255:
            run += 1
        out += bytes((run, v))
        i += run
    return bytes(out)


def read_levels(data: bytes) -> list:
    """The levels of a pak as [(flag, w, h, cells)], as build_game
    stores them; raises ValueError on a malformed header, index or RLE."""
    if len(data) < 8 + 37 * 4 or data[:8] != PAK_MAGIC:
        raise ValueError("not a pak")
    hdr = struct.unpack_from("<37I", data, 8)
    if hdr[0] != PAK_VERSION:
        raise ValueError(f"unsupported pak version {hdr[0]}")
    index, count = hdr[23], hdr[24]
    if index > len(data) or count > (len(data) - index) // 16:
        raise ValueError("level index outside pak")
    out = []
    for i in range(count):
        off, size, w, h, flag = struct.unpack_from("<IIHHB", data, index + i * 16)
        if off > len(data) or size > len(data) - off or size % 2:
            raise ValueError(f"level {i + 1}: invalid RLE bounds")
        cells = bytearray()
        for at in range(off, off + size, 2):
            run, value = data[at], data[at + 1]
            if not run:
                raise ValueError(f"level {i + 1}: zero RLE run")
            cells += bytes((value,)) * run
        if len(cells) != w * h:
            raise ValueError(f"level {i + 1}: {len(cells)} cells for {w}x{h}")
        out.append((flag, w, h, bytes(cells)))
    return out
