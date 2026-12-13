#!/usr/bin/env python3
"""
totm_extract.py -- asset extractor for the "Tomb of the Mask" family.

    python3 builder/totm_builder/totm_extract.py <game.apk | game.xapk | dir> [out_root] [--ui=other.apk]
    python3 builder/totm_builder/totm_extract.py --both <tom.apk> <color.xapk> [out_root]
    python3 builder/totm_builder/totm_extract.py --audio <game.apk | game.xapk> [out_dir]
    python3 builder/totm_builder/totm_extract.py --levels <game.apk | game.xapk> [report_dir]

Writes build/<Game>/game.pak (what the PSP runtime loads) plus previews.

Method
------
The titles are Unity/IL2CPP: the *code* is not extractable, the *data* is.  This
tool pulls out

  * the level grids  - TextAsset "stages" (TOM, 550 records) / "levels" (Color)
  * the wall art     - SpriteAtlas "_tiles" / "game_tiles": the 6x6 autotile
                       quarter sprites every wall is assembled from
  * the object art   - SpriteAtlas "_objects" / "game_objects"
  * the player art   - Sprites "<skin>_Char_<anim>_<n>"

The C runtime supplies the rules (dash until a wall, pickups, hazards, exit).

Why the wall art is assembled, not stamped
------------------------------------------
A wall cell is *not* one sprite.  The original (WallController) draws each cell
as four 6x6 quarter sprites chosen from the cell's four neighbours:

    no wall up/left                     -> corner
    wall on both sides, not diagonal    -> inner corner
    wall on one side only               -> edge
    otherwise                           -> nothing (the neighbour draws it)

so quarters tile into continuous walls of any shape.  Stamping one whole "wall
tile" per cell is what made this project look like a checkerboard.

Colours
-------
Every sprite in these atlases is a white+black mask (white = ink, black = ink,
alpha = shape).  The game tints white and leaves black black, which is exactly
what GU_TFX_MODULATE does with a vertex colour, so the pak ships the masks
unchanged and the runtime multiplies by the zone colour.

Level values (the original's LevelTileType, cross-checked against NumPlay's port
of the same code and against the official per-stage dot counts):

    0 empty      1 entrance   2 exit       3 wall       4 star
    5 inner      7 ice        8 spikes     12 close     19 coin/dot
    31 dot       49..55 portal H           61..67 portal V
    56,57,68,69 tramplins    73,74,85,97 cannons   76..79,88..91 bats/platforms
    98 trap spikes           102 fish       109,110 rotors   114 bonus wall
    121 timer wall           145..148 powerups             200 brick
"""

from __future__ import annotations

import atexit
import json
import os
import re
import shutil
import struct
import sys
import tempfile
import zipfile

try:
    import UnityPy
except ImportError:  # pragma: no cover
    sys.exit("UnityPy missing: pip install UnityPy")

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import level_versions  # noqa: E402

# --------------------------------------------------------------------------
# pak layout -- keep in sync with src/common/pak.h
# --------------------------------------------------------------------------
PAK_MAGIC = b"TOTMPK2\0"
PAK_VERSION = 5

PAK_HDR = 160         # header is padded to a 16-byte boundary
PAK_RECT = 8          # u16 x, y, w, h
PAK_PAIR = 4          # u16 first, count
PAK_GLYPH = 16        # u32 cp; u16 x,y,w,h; i8 ox; u8 oy; u8 adv; u8 pad

# The font is a 64px pixel font: its strokes are exactly 8 texels wide, so
# dividing by 4 gives 2px strokes and a 10px cap height -- legible body text on
# a 480x272 screen, and scaling by 2 makes headings.
FONT_SCALE = 4
FONT_W = 256
FONT_H = 256

GAME_TOM = 1
GAME_COLOR = 2

TILE_PX = 24          # screen size of one tile: 20 x 11 tiles on a PSP

# Sprites are packed at 2x their 6x6 texel size, so a quarter is exactly half a
# 24px tile -- no rounding, no seams.
SS = 2

ATLAS_W = 512
ATLAS_H = 512

# --------------------------------------------------------------------------
# level vocabulary
# --------------------------------------------------------------------------
T_EMPTY = 0
T_ENTER = 1
T_EXIT = 2
T_WALL = 3
T_STAR = 4
T_INNER = 5
T_ICE = 7
T_SPIKES = 8
T_COIN = 19
T_DOT = 31
T_PORTAL_H = 49
T_PORTAL_V = 61
T_MSPIKES = 98
T_TIMER = 121
T_BONUS_WALL = 114
T_BRICK = 200

# What stops a dash (the original's raycast layers).
SOLID = {
    T_WALL, T_INNER, T_SPIKES, T_MSPIKES, T_BONUS_WALL, T_BRICK,
    73, 74, 85, 97,          # cannons
    102, 109, 110,           # fish, rotors
}

# Drawn by the wall autotile (spikes draw themselves).
WALL_LOOK = {T_WALL, T_INNER, T_SPIKES, T_MSPIKES, T_BONUS_WALL, T_BRICK}

# Collision classes written into the pak's 256-byte table.
COLL_WALK = 0
COLL_SOLID = 1
COLL_STAR = 2
COLL_ENT = 3
COLL_EXIT = 4
COLL_COIN = 5
COLL_ICE = 6
COLL_SPIKE = 7

PICKUPS = {T_COIN, T_DOT}


def portal_pair(v: int) -> int:
    if T_PORTAL_H <= v <= T_PORTAL_H + 6:
        return v - T_PORTAL_H
    if T_PORTAL_V <= v <= T_PORTAL_V + 6:
        return v - T_PORTAL_V
    return -1


# --------------------------------------------------------------------------
# input resolution
# --------------------------------------------------------------------------
DATA_DIR = "assets/bin/Data/"


def _data_members(names):
    """The serialized-data members of one APK: the packed data.unity3d bundle
    (newer Unity builds) or the loose top-level files of assets/bin/Data
    (older builds: level0, sharedassets*.assets(.splitN), *.resource, ...)."""
    packed = [n for n in names if n.endswith(DATA_DIR + "data.unity3d")]
    if packed:
        return packed
    loose = []
    for n in names:
        i = n.find(DATA_DIR)
        rest = n[i + len(DATA_DIR):] if i >= 0 else ""
        if rest and "/" not in rest:
            loose.append(n)
    has_manager = any(re.search(r"/(globalgamemanagers|mainData)(\.assets)?(\.split0)?$", n)
                      for n in loose)
    return loose if has_manager else []


def resolve_unity_payload(path: str):
    """Return (apk_path, tmp_holder) where apk_path holds assets/bin/Data."""
    if os.path.isdir(path):
        return path, None
    if not zipfile.is_zipfile(path):
        raise SystemExit(f"not a zip/apk: {path}")

    with zipfile.ZipFile(path) as z:
        names = z.namelist()
        if _data_members(names):
            return path, None
        cands = [n for n in names if n.endswith(".apk")]
        if not cands:
            raise SystemExit("no Unity data and no nested .apk found")

        tmp = tempfile.TemporaryDirectory(prefix="totm_xapk_")
        best, best_score = None, -1
        for n in cands:
            z.extract(n, tmp.name)
            p = os.path.join(tmp.name, n)
            try:
                with zipfile.ZipFile(p) as iz:
                    score = len(_data_members(iz.namelist()))
            except zipfile.BadZipFile:
                score = -1
            if score > best_score:
                best, best_score = p, score
        if best_score <= 0:
            raise SystemExit("nested apks contain no Unity payload")
        return best, tmp


def extract_unity(path: str) -> str:
    """A path UnityPy.load accepts for the package's serialized data: the
    data.unity3d file, or a directory of the loose Data files. Either way the
    *.resource / *.resS streams sit next to it (AudioClip / texture data)."""
    apk, tmp = resolve_unity_payload(path)
    if os.path.isdir(apk):
        for candidate in (os.path.join(apk, "assets", "bin", "Data", "data.unity3d"),
                          os.path.join(apk, "data.unity3d")):
            if os.path.isfile(candidate):
                return candidate
        for base in (os.path.join(apk, "assets", "bin", "Data"), apk):
            if _data_members(DATA_DIR + f for f in os.listdir(base)
                             if os.path.isfile(os.path.join(base, f))):
                return base
        raise SystemExit(f"no Unity data inside directory: {apk}")
    work = tempfile.mkdtemp(prefix="totm_data_")
    atexit.register(shutil.rmtree, work, True)
    with zipfile.ZipFile(apk) as z:
        names = z.namelist()
        members = _data_members(names)
        if not members:
            raise SystemExit("no Unity data inside apk")
        if members[0].endswith("data.unity3d"):
            # the bundle's streamed resources are siblings of data.unity3d
            members += [n for n in names if n.startswith(members[0][:-len("data.unity3d")])
                        and "/" not in n[len(members[0]) - len("data.unity3d"):]
                        and n.endswith((".resource", ".resS"))]
        for n in members:
            z.extract(n, work)
    first = os.path.join(work, members[0])
    return first if first.endswith("data.unity3d") else os.path.dirname(first)


def text_assets(path: str) -> dict:
    """{name: bytes} of every TextAsset in the package (first of a name wins)."""
    env = UnityPy.load(extract_unity(path))
    text = {}
    for o in env.objects:
        if o.type.name != "TextAsset":
            continue
        try:
            d = o.read()
        except Exception:
            continue
        b = d.m_Script
        if isinstance(b, str):
            b = b.encode("utf-8", "surrogateescape")
        text.setdefault(d.m_Name, b)
    return text


# --------------------------------------------------------------------------
# level blob: repeat { u8 flag; u8 w; u8 h; u8 cell[w*h] }, bottom row first
# --------------------------------------------------------------------------
def parse_grid_blob(blob: bytes):
    out, i = [], 0
    while i + 3 <= len(blob):
        flag, w, h = blob[i], blob[i + 1], blob[i + 2]
        n = w * h
        if w == 0 or h == 0 or i + 3 + n > len(blob):
            break
        out.append((flag, w, h, blob[i + 3:i + 3 + n]))
        i += 3 + n
    if i != len(blob):
        print(f"    ! blob tail not consumed: {len(blob) - i} bytes",
              file=sys.stderr)
    return out


def parse_sections_blob(blob: bytes):
    """Arcade sections: [type, size, size cells of a 13-wide section]...
    Returns [(type, w, h, cells)]; types must be grouped in ascending order."""
    out, i = [], 0
    while i < len(blob):
        if i + 2 > len(blob):
            raise SystemExit(f"sections: truncated header at {i}")
        t, n = blob[i], blob[i + 1]
        if n == 0 or n % 13 or i + 2 + n > len(blob):
            raise SystemExit(f"sections: bad record size {n} at {i}")
        out.append((t, 13, n // 13, blob[i + 2:i + 2 + n]))
        i += 2 + n
    types = [r[0] for r in out]
    if types != sorted(types) or max(types) > 14:
        raise SystemExit("sections: types are not grouped 0..14")
    return out


def write_sections(blob: bytes, out_dir: str):
    secs = parse_sections_blob(blob)
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, "sections.bin")
    with open(path, "wb") as f:
        f.write(blob)
    print(f"[+] sections : {path} ({len(secs)} sections, {len(blob)} bytes)")
    return path


# --------------------------------------------------------------------------
# sprite extraction
# --------------------------------------------------------------------------
def _box(tex: Image.Image, rect):
    """Unity textureRect (origin bottom-left) -> PIL box (origin top-left)."""
    w, h = int(round(rect.width)), int(round(rect.height))
    x = int(round(rect.x))
    top = tex.height - int(round(rect.y)) - h
    return x, top, x + w, top + h


def all_sprites(env) -> dict:
    """{sprite_name: RGBA}, read from the Sprite objects themselves.

    Reading the Sprites is not optional.  A SpriteAtlas' `m_RenderDataMap` is a
    list whose order does *not* follow `m_PackedSpriteNamesToIndex` in these
    builds, so pairing them by index hands `Dot_game` the rect of `Teeth_1` and
    every object comes out as the wrong picture.  Sprite.m_RD (which
    `sprite.image` uses) is per-sprite and correct.

    Atlas-mapped sprites report a 0x0 `m_Rect` (the real one lives in the
    atlas), so the image is what we read: it is already cropped to the sprite.
    """
    out = {}
    for o in env.objects:
        if o.type.name != "Sprite":
            continue
        try:
            d = o.read()
            im = d.image.convert("RGBA")
        except Exception:
            continue
        if im.width == 0 or im.height == 0:
            continue
        out.setdefault(d.m_Name, im)
    return out


def variants(sprites: dict, base: str):
    """All frames of a sprite family, ordered: base, base_1, base_2, ..."""
    names = [n for n in sprites
             if n == base or (n.startswith(base + "_")
                              and n[len(base) + 1:].isdigit())]
    if base in names:
        names.remove(base)
        names.insert(0, base)
    else:
        names.sort(key=lambda n: int(n.rsplit("_", 1)[1]))
    return [sprites[n] for n in names]


def family(sprites: dict, bases, max_side=48):
    """The best-matching animation family for the first base that has one.

    Frames of different sizes are grouped; the largest group wins (ties: the
    smaller sprite), so a stray 300x48 "Exit_3" banner cannot join the 12x12
    per-cell exit frames and make them jump size.
    """
    for b in bases:
        fr = variants(sprites, b)
        if not fr:
            continue
        groups = {}
        for im in fr:
            if im.width > max_side or im.height > max_side:
                continue
            groups.setdefault(im.size, []).append(im)
        if not groups:
            continue
        best = max(groups.items(), key=lambda kv: (len(kv[1]), -kv[0][0]))
        return best[1]
    return []


# The wall autotile's 12 parts, in the order the runtime indexes them:
# corners UL UR DL DR, inner corners UL UR DL DR, edges U L R D.
WALL_PARTS = ["Corner_u_l", "Corner_u_r", "Corner_d_l", "Corner_d_r",
              "Inner_u_l", "Inner_u_r", "Inner_d_l", "Inner_d_r",
              "Wall_u", "Wall_l", "Wall_r", "Wall_d"]

SPIKE_PARTS = ["Corner_spikes_u_l", "Corner_spikes_u_r",
               "Corner_spikes_d_l", "Corner_spikes_d_r",
               "Spikes_u", "Spikes_l", "Spikes_r", "Spikes_d"]

MSPIKE_PARTS = ["Corner_M_spikes_u_l", "Corner_M_spikes_u_r",
                "Corner_M_spikes_d_l", "Corner_M_spikes_d_r",
                "M_Spikes_u", "M_Spikes_l", "M_Spikes_r", "M_Spikes_d"]

SECRET_PARTS = ["Secret_Corner_u_l", "Secret_Corner_u_r",
                "Secret_Corner_d_l", "Secret_Corner_d_r",
                "Secret_Inner_u_l", "Secret_Inner_u_r",
                "Secret_Inner_d_l", "Secret_Inner_d_r",
                "Secret_u", "Secret_l", "Secret_r", "Secret_d"]

# The chrome the menus are made of: the game's own logo, stars, lock, buttons.
# Read from the package like everything else, so the menus are the game's art
# and not a look-alike drawn by hand.  Color ships only some of these, so the
# packer borrows the rest from the other package (see borrow_ui).
# (role, sprite bases, animated)
UI_ROLES = [
    ("logo", ["Logo_reveal_13"], False),   # the finished "TOMB OF THE MASK"
    ("plate", ["UISprite"], False),        # the rounded plate every button sits on
    ("star_big", ["Star_big_1"], False),   # a star earned
    ("star_off", ["Star_big_2"], False),   # a star still to earn (outline)
    ("star_small", ["Star_small"], False),
    ("lock", ["Lock_icon"], False),
    ("coin", ["icon_coin"], False),
    ("play", ["Play"], False),
    ("pause", ["Pause_button"], False),
    ("restart", ["Restart"], False),
    ("back", ["Back"], False),
    ("close", ["Close"], False),
    ("arrow", ["Arrow"], False),
    ("map_sel", ["Map_selected"], False),  # the level tile
    ("level_back", ["Level_back"], False),
    ("level_bar", ["Level_bar"], False),
    ("exp_back", ["Exp_bar_back"], False),
    ("exp_fill", ["Exp_bar"], False),
    ("settings", ["Settings_button"], False),
    ("music_on", ["Icon_music_on"], False),
    ("music_off", ["Icon_music_off"], False),
    ("sound_on", ["Icon_sound_on"], False),
    ("sound_off", ["Icon_sound_off"], False),
    ("language", ["icon_language"], False),
    ("settings_line", ["Line_for_settings"], False),
    # Unity UI uses these as sliced images.  Keep them separate from the
    # gameplay chrome: stretching a 32px background as one quad is what made
    # the PSP panels look like blurred white rectangles.
    ("ui_background", ["Background"], False),
    ("ui_button", ["button_normal", "Button"], False),
    ("ui_button_highlighted", ["Button_tap"], False),
    ("mission_map", ["Mission_1_Map_1"], False),
    ("mission_arcade", ["Mission_2_Arcade_1"], False),
    ("mission_dots", ["Mission_3_Dots"], False),
    ("mission_stars", ["Mission_4_Stars"], False),
    ("mission_no_revive", ["Mission_5_Map_2"], False),
    ("mission_all_dots", ["Mission_6_Map_3"], False),
    ("mission_score", ["Mission_7_Arcade_2"], False),
    ("mission_wheel", ["Mission_8_Spin"], False),
    ("hub_missions", ["Missions_icon"], False),
    ("hub_chest", ["Chest_small"], False),
]

# The Original shop's sixteen masks are the first sixteen numbered character
# skins.  Keep their real idle artwork in the pak instead of using the single
# generic Switch placeholder (Masks_shop_big).
UI_ROLES += [
    (f"mask_{i}", [f"{i}_Char_idle_1"], False)
    for i in range(16)
]

# Object roles the runtime asks for, in pak order.
OBJ_ROLES = [
    ("dot", ["Dot_game"]),
    ("coin", ["Coin"]),
    ("star", ["Star"]),
    ("exit", ["Exit"]),
    ("portal", ["Portal"]),
    ("tramp", ["Tramplin"]),
    ("cannon", ["Cannon"]),
    ("ice", ["Ice"]),
    ("rotor", ["Rotor"]),
    ("fish", ["fish_hedgehog"]),
    ("bat", ["Bat"]),
    ("wheel", ["Wheel_1"]),
    ("teeth", ["Teeth"]),
    ("timer", ["Timer_wall_0", "Timer_wall"]),
    ("platform", ["Platform"]),
    ("addict", ["Coin_addict"]),
    ("freeze", ["Freeze"]),
    ("magnet", ["Magnet"]),
    ("boost", ["Scores"]),
    ("snake", ["Snake"]),
    ("trap_spikes", ["M_Spikes_attack"]),
    ("bullet", ["Cannon_bolid"]),
]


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
        g = g.transpose(Image.Transpose.FLIP_TOP_BOTTOM)
        gw = max(1, (uw + scale // 2) // scale)
        gh = max(1, (uh + scale // 2) // scale)
        small = g.resize((gw, gh), Image.LANCZOS)
        # threshold: the source is pure 0/255, resampling blurs it
        small = small.point(lambda v: 255 if v > 110 else 0)
        box = small.getbbox()
        adv = max(1, int(round((r.advance or r.width) / scale)))

        if box is None:                       # a blank glyph (space)
            glyphs.append((r.index, 0, 0, 0, 0, 0, 0, adv))
            continue
        bx0, by0, bx1, by1 = box
        gw, gh = bx1 - bx0, by1 - by0
        # `vert.y` is the glyph top above the baseline (Unity units = texels)
        top_above_base = int(round((r.vert.y or 0) / scale))
        oy = max(0, min(255, top_above_base - by0))
        sl = alloc(gw, gh)
        if sl is None:
            continue
        # white ink + alpha: GU_TFX_MODULATE then tints it with the vertex colour
        white = Image.new("RGBA", (gw, gh), (255, 255, 255, 255))
        white.putalpha(small.crop(box))
        atlas.alpha_composite(white, sl)
        ox = int(round((r.vert.x or 0) / scale)) + bx0
        glyphs.append((r.index, sl[0], sl[1], gw, gh, ox, oy, adv))

    if not glyphs:
        return None

    # cap height: the tallest glyph that sits on the baseline
    caps = [g[6] for g in glyphs if g[5] >= -1 and g[7] > 0 and g[3] > 0]
    cap = max(caps) if caps else ascent
    return atlas, glyphs, (ascent, max(1, cap), line)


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


def collision_of(v: int) -> int:
    if v == T_STAR:
        return COLL_STAR
    if v == T_ENTER:
        return COLL_ENT
    if v == T_EXIT:
        return COLL_EXIT
    if v in PICKUPS:
        return COLL_COIN
    if v == T_ICE:
        return COLL_ICE
    if v in (T_SPIKES, T_MSPIKES):
        return COLL_SPIKE
    if v in SOLID or v == T_TIMER:
        return COLL_SOLID
    return COLL_WALK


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


# --------------------------------------------------------------------------
# main
# --------------------------------------------------------------------------
def audio_banks(path):
    """(clip name, FSB bank bytes) of every AudioClip with a streamed resource"""
    data = extract_unity(path)
    base = data if os.path.isdir(data) else os.path.dirname(data)
    env = UnityPy.load(data)
    for obj in env.objects:
        if obj.type.name != "AudioClip":
            continue
        clip = obj.read()
        resource = clip.m_Resource
        if not resource or not resource.m_Source or not resource.m_Size:
            continue
        source = os.path.join(base, os.path.basename(resource.m_Source))
        if not os.path.isfile(source):
            print(f"[!] missing audio resource: {source}", file=sys.stderr)
            continue
        with open(source, "rb") as f:
            f.seek(resource.m_Offset)
            blob = f.read(resource.m_Size)
        if len(blob) != resource.m_Size:
            raise SystemExit(f"truncated audio: {clip.m_Name}")
        yield re.sub(r"[^A-Za-z0-9_.-]", "_", clip.m_Name), obj.path_id, blob


def extract_audio_banks(path, out):
    """Extract named original FSB banks; no bundled or synthesized audio."""
    os.makedirs(out, exist_ok=True)
    count = 0
    for name, path_id, blob in audio_banks(path):
        with open(os.path.join(out, f"{name}_{path_id}.fsb"), "wb") as f:
            f.write(blob)
        count += 1
    print(f"[+] audio    : {count} original FMOD banks in {out}")


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    if argv[1] == "--audio":
        if len(argv) not in (3, 4):
            raise SystemExit("Usage: totm_extract.py --audio <game.apk | game.xapk> [out_dir]")
        extract_audio_banks(argv[2], argv[3] if len(argv) == 4 else "build/audio")
        return 0
    if argv[1] == "--levels":
        return level_versions.main([argv[0]] + argv[2:])
    if argv[1] == "--sections":
        if len(argv) not in (3, 4):
            raise SystemExit("Usage: totm_extract.py --sections <tom.apk> [out_dir]")
        env = UnityPy.load(extract_unity(argv[2]))
        for o in env.objects:
            if o.type.name == "TextAsset":
                d = o.read()
                if d.m_Name == "sections":
                    b = d.m_Script
                    if isinstance(b, str):
                        b = b.encode("utf-8", "surrogateescape")
                    write_sections(b, argv[3] if len(argv) == 4 else "build/TombOfTheMask")
                    return 0
        raise SystemExit("no sections TextAsset found")
    if argv[1] == "--both":
        if len(argv) not in (4, 5):
            raise SystemExit("Usage: totm_extract.py --both <tom.apk> <color.xapk> [out_root]")
        tom, color = argv[2:4]
        out = argv[4] if len(argv) == 5 else "build"
        rc = main([argv[0], tom, out])
        if rc:
            return rc
        return main([argv[0], color, out, "--ui=" + tom])
    inp = argv[1]
    out_root = "build"
    ui_from = None
    args = [a for a in argv[2:] if not a.startswith("--ui=")]
    for a in argv[2:]:
        if a.startswith("--ui="):
            ui_from = a.split("=", 1)[1]
    if args:
        out_root = args[0]

    unity = extract_unity(inp)
    print(f"[*] unity    : {unity} ({os.path.getsize(unity)} bytes)")

    env = UnityPy.load(unity)

    text = {}
    for o in env.objects:
        if o.type.name != "TextAsset":
            continue
        try:
            d = o.read()
        except Exception:
            continue
        b = d.m_Script
        if isinstance(b, str):
            b = b.encode("utf-8", "surrogateescape")
        text.setdefault(d.m_Name, b)

    # Levels: found by name or by shape (level_versions.find_level_blob), cell
    # values mapped onto the runtime's numbering by LevelTileType name, read
    # from this package's own metadata; unknown values are reported, kept.
    blob_name, levels = level_versions.find_level_blob(text)
    if not levels:
        raise SystemExit("no level blob found (stages / levels / any grid TextAsset)")
    if blob_name == "stages" or "sections" in text:
        game_id, name, goal = GAME_TOM, "TombOfTheMask", 0
    else:
        game_id, name, goal = GAME_COLOR, "TombOfTheMaskColor", 1
    meta_ver, enum = level_versions.tile_table(inp)
    if not enum:
        print("    ! LevelTileType not readable: values used as 1.15.1's", file=sys.stderr)
    rep, remap = level_versions.version_report(inp, blob_name, levels, enum, meta_ver)
    levels = level_versions.apply_remap(levels, remap)
    print("[*] levels   : " + level_versions.summary(rep))
    if game_id == GAME_TOM and len(levels) != 550:
        print(f"    ! {len(levels)} stages (1.15.1 has 550)", file=sys.stderr)

    print(f"[*] game     : {name}   {len(levels)} levels   goal={goal}")
    for i in range(min(3, len(levels))):
        f, w, h, c = levels[i]
        print(f"    lv{i}: {w}x{h} flag={f} cells={len(c)}")

    sprites = all_sprites(env)
    print(f"[*] art      : {len(sprites)} sprites")
    tiles = {n: im for n, im in sprites.items()
             if re.match(r"^(\d_)?(Wall|Corner|Inner)_|^Secret_|^Spikes_|"
                         r"^Corner_spikes_|^M_Spikes_|^Corner_M_spikes_|^Wheel_",
                         n)}
    objects = {n: im for n, im in sprites.items()
               if re.match(r"^(Dot|Coin|Star|Exit|Portal|Tramplin|Cannon|Ice|"
                           r"Rotor|fish|Bat|Teeth|Timer_wall|Platform|Freeze|"
                           r"Magnet|Scores|Monkey|Scull|Snake|M_Spikes_attack|"
                           r"LevelExit|Rock|Bullet|lightning|wall_bg)", n)}
    if not tiles:
        raise SystemExit("no tile sprites found")
    print(f"             : {len(tiles)} wall parts, {len(objects)} objects")

    # --- player frames ---
    pat = re.compile(r"^(\d+)_Char_(idle|run|flight|arrive|long_jump)_(\d+)$")
    charsprites = {n: im for n, im in sprites.items() if pat.match(n)}

    skins = {}
    for n, im in charsprites.items():
        m = pat.match(n)
        if not m:
            continue
        skins.setdefault(int(m.group(1)), {}).setdefault(
            m.group(2), []).append((int(m.group(3)), im))

    player_anims, skin_used = {}, None
    for skin in sorted(skins):
        anims = {k: [im for _, im in sorted(v)] for k, v in skins[skin].items()}
        if anims.get("idle") and anims.get("run"):
            player_anims, skin_used = anims, skin
            break
    print(f"[*] player   : skin {skin_used} "
          + ", ".join(f"{k}={len(v)}" for k, v in player_anims.items()))

    # --- the game's own pixel font (ASCII + Cyrillic -> the UI needs no art) --
    font = extract_font(env)
    if font:
        fa, fg, fm = font
        print(f"[*] font     : {len(fg)} glyphs, {fa.size[0]}x{fa.size[1]}, "
              f"ascent={fm[0]} cap={fm[1]} line={fm[2]}")
    else:
        print("[*] font     : none found")

    out = os.path.join(out_root, name)
    pak_path = os.path.join(out, "game.pak")
    if "sections" in text:
        write_sections(text["sections"], out)

    # The menus need the logo and the buttons, which live in the sprite set.
    # Color ships a reduced set, so a title may borrow the other title's chrome
    # (--ui=<other package>) instead of going without a logo.
    ui_sprites = dict(sprites)
    if ui_from:
        uenv = UnityPy.load(extract_unity(ui_from))
        for k, v in all_sprites(uenv).items():
            ui_sprites.setdefault(k, v)

    A, wall, spikes, mspikes, objs, res = build_game(
        levels, tiles, objects, player_anims, game_id, name, pak_path, goal,
        font, ui_sprites)
    print(f"[+] pak      : {res['pak']} ({res['bytes']} bytes, "
          f"{res['levels']} levels, {res['sprites']} sprites, "
          f"{res['glyphs']} glyphs)")

    for idx in (0, 30, 4):
        if idx < len(levels):
            preview(A, wall, objs, levels, idx,
                    os.path.join(out, f"preview_level{idx}.png"))
    A.img.save(os.path.join(out, "atlas.png"))
    if font:
        font[0].save(os.path.join(out, "font.png"))

    with open(os.path.join(out, "manifest.json"), "w") as f:
        json.dump({"game": name, "game_id": game_id, "goal": goal,
                   "levels": len(levels), "sprites": res["sprites"],
                   "pak_bytes": res["bytes"],
                   "player_frames": res["player_frames"],
                   "player_anims": res["player_anims"],
                   "glyphs": res["glyphs"],
                   "wall_styles": len(wall),
                   "objects": [r for r, _ in OBJ_ROLES],
                   "ui": [r for r, _, _ in UI_ROLES]}, f, indent=2)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
