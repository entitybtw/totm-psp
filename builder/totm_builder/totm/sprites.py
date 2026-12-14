"""
totm/sprites.py -- sprites read from the package and the roles the pak gives
them.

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
"""

from __future__ import annotations

from PIL import Image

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
