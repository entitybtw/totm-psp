"""
totm/font.py -- the game's own bitmap font, cut into the pak's glyph atlas.
"""

from __future__ import annotations

from PIL import Image

# The font is a 64px pixel font: its strokes are exactly 8 texels wide, so
# dividing by 4 gives 2px strokes and a 10px cap height -- legible body text on
# a 480x272 screen, and scaling by 2 makes headings.
FONT_SCALE = 4
FONT_W = 256
FONT_H = 256


# --------------------------------------------------------------------------
# the game's own pixel font (it carries Cyrillic, so the UI needs no new art)
# --------------------------------------------------------------------------
def extract_font(env, scale=FONT_SCALE):
    """Bake the game's bitmap font into a small atlas + a glyph table.

    The font ("hm_pxl_01-Regular", 64px) is a Unity bitmap font whose glyphs
    live in one 512x1024 alpha texture.  Its strokes are 8 texels wide, so one
    texel per `scale` pixels gives crisp 2px strokes at body size.

    Returns (atlas RGBA image, glyph list, (ascent, cap, line)) or None.
    """
    font = None
    for o in env.objects:
        if o.type.name != "Font":
            continue
        try:
            d = o.read()
        except Exception:
            continue
        if d.m_Name == "hm_pxl_01-Regular":
            font = d
            break
    if font is None:
        return None

    tex = font.m_Texture.read().image.convert("RGBA").getchannel("A")
    tw, th = tex.size
    tpx = tex.load()
    ascent = max(1, int(round(font.m_Ascent / scale)))
    line = max(ascent + 2, int(round(font.m_LineSpacing / scale)))

    # keep ASCII, Latin-1, Cyrillic and a few symbols; skip the private-use
    # blocks and the CJK/KR sheets the other fonts carry.
    keep = []
    for r in font.m_CharacterRects:
        cp = r.index
        if cp < 32:
            continue
        if not (32 <= cp < 0x250 or 0x400 <= cp < 0x530):
            continue
        if r.advance is None:
            continue
        if not r.uv or not r.uv.width or r.uv.width <= 0:
            continue
        keep.append(r)
    if not keep:
        return None

    atlas = Image.new("RGBA", (FONT_W, FONT_H), (255, 255, 255, 0))
    glyphs = []
    x = y = 0
    row_h = 0

    def alloc(w, h):
        nonlocal x, y, row_h
        if x + w > FONT_W:
            x = 0
            y += row_h + 1
            row_h = 0
        if y + h > FONT_H:
            return None
        out = (x, y)
        x += w + 1
        row_h = max(row_h, h)
        return out

    for r in sorted(keep, key=lambda r: r.index):
        u = r.uv
        ux = int(round(u.x * tw))
        uw = int(round(u.width * tw))
        uh = int(round(-u.height * th))
        if uw <= 0 or uh <= 0:
            continue
        # textureRect.y is measured from the bottom; the font rect's own height
        # is negative because Unity stores it flipped.
        uy_top = th - int(round(u.y * th))
        # 64px glyph -> scale it down; find the ink box so glyphs sit tight
        g = tex.crop((ux, max(0, uy_top), ux + uw, max(0, uy_top) + uh))
        # stored upside down; "flipped" glyphs are turned a quarter clockwise
        g = g.transpose(Image.Transpose.ROTATE_90 if r.flipped else Image.Transpose.FLIP_TOP_BOTTOM)
        adv = max(1, int(round((r.advance or r.width) / scale)))
        if r.flipped:
            # The quarter-turned rect can put a glyph off the 8-texel grid;
            # crop to its ink box first, then average whole font pixels.
            box = g.point(lambda v: 255 if v >= 128 else 0).getbbox()
            if box is None:
                glyphs.append((r.index, 0, 0, 0, 0, 0, 0, adv))
                continue
            gw = max(1, round((box[2] - box[0]) / scale))
            gh = max(1, round((box[3] - box[1]) / scale))
            small = g.crop(box).resize((gw, gh), Image.BOX)
            small = small.point(lambda v: 255 if v >= 110 else 0)
            ox = int(round(((r.vert.x or 0) + box[0]) / scale))
            top_above_base = int(round(((r.vert.y or 0) - box[1]) / scale))
        else:
            gw = max(1, (uw + scale // 2) // scale)
            gh = max(1, (uh + scale // 2) // scale)
            small = g.resize((gw, gh), Image.LANCZOS)
            # threshold: the source is pure 0/255, resampling blurs it
            small = small.point(lambda v: 255 if v > 110 else 0)
            ox = int(round((r.vert.x or 0) / scale))
            top_above_base = int(round((r.vert.y or 0) / scale))
        box = small.getbbox()
        if box is None:                       # a blank glyph (space)
            glyphs.append((r.index, 0, 0, 0, 0, 0, 0, adv))
            continue
        bx0, by0, bx1, by1 = box
        gw, gh = bx1 - bx0, by1 - by0
        small = small.crop(box)
        ox += bx0
        oy = max(0, min(255, top_above_base - by0))
        sl = alloc(gw, gh)
        if sl is None:
            continue
        # white ink + alpha: GU_TFX_MODULATE then tints it with the vertex colour
        white = Image.new("RGBA", (gw, gh), (255, 255, 255, 255))
        white.putalpha(small)
        atlas.alpha_composite(white, sl)
        glyphs.append((r.index, sl[0], sl[1], gw, gh, ox, oy, adv))

    if not glyphs:
        return None

    # cap height: the tallest glyph that sits on the baseline
    caps = [g[6] for g in glyphs if g[5] >= -1 and g[7] > 0 and g[3] > 0]
    cap = max(caps) if caps else ascent
    return atlas, glyphs, (ascent, max(1, cap), line)


def add_glyphs(atlas, glyphs, extra):
    """Append extra glyphs to an atlas from extract_font, under its existing rows.

    extra: {codepoint: (RGBA image, left, top, advance)} in font pixels, with
    top measured downward from the baseline (lang_art.font_glyphs); the CFNT
    glyph stores ox = left, oy = -top.  Returns the whole glyph list sorted by
    codepoint.  Raises ValueError if the atlas fills up or a glyph does not fit
    the CFNT fields.
    """
    have = {g[0] for g in glyphs}
    dup = sorted(set(extra) & have)
    if dup:
        raise ValueError('font glyphs already packed: ' + ', '.join(f'U+{cp:04X}' for cp in dup))
    width, height = atlas.size
    bottom = max((g[2] + g[4] for g in glyphs if g[3] and g[4]), default=0)
    x, y = 0, (bottom + 1 if bottom else 0)
    row_h = 0
    out = list(glyphs)
    for cp in sorted(extra):
        img, left, top, adv = extra[cp]
        ox, oy = int(left), -int(top)
        if not (-128 <= ox <= 127):
            raise ValueError(f'font glyph U+{cp:04X}: offset x {ox} out of range')
        if not (0 <= oy <= 255 and 0 <= adv <= 255):
            raise ValueError(f'font glyph U+{cp:04X}: vertical offset/advance {oy}/{adv} out of range')
        img = img.convert('RGBA')
        if img.getchannel('A').getbbox() is None:
            out.append((cp, 0, 0, 0, 0, ox, oy, adv))
            continue
        w, h = img.size
        if w > width or h > height:
            raise ValueError(f'font glyph U+{cp:04X} ({w}x{h}) does not fit a {width}x{height} atlas')
        if x + w > width:
            x = 0
            y += row_h + 1
            row_h = 0
        if y + h > height:
            raise ValueError(f'font atlas full: no room for glyph U+{cp:04X} ({w}x{h}) '
                             f'in {width}x{height} at row {y}')
        atlas.alpha_composite(img, (x, y))
        out.append((cp, x, y, w, h, ox, oy, adv))
        x += w + 1
        row_h = max(row_h, h)
    return sorted(out, key=lambda g: g[0])
