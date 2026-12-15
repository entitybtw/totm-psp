"""Pack the selected art, strings and sounds of the user's Android APK into
the PSP game's data entries.

Inputs are the user's own files; nothing here is written to the source tree.

Entries (see src/platform/data.h for the container):
  res.pak         the APK sprites the engine draws, in 512x512 4-bit (CLUT)
                  pages at their original resolution, trimmed to their opaque
                  box; white/black-only art is flagged so the runtime can
                  apply colour/brightness/ghost effects as a vertex tint.
  tables          (TBL2) the font glyphs, every APK language's
                  strings and the full-colour splash logos (src/common/res.c)
  sfx             selected original Android clips, 22050 Hz mono s16
  music_*.ogg     menu and game music, the logo jingle (22050 Hz mono Vorbis)

res.pak layout (little endian), read by src/common/res.c:
  "RESPAK3\\0" u32 n_entries u32 n_pages
  entry[n]: char name[40] u8 pad u8 page u8 flags u8 res
              u16 x y w h  i16 left top (box corner relative to the rotation
              centre, 1x units, y down)
  palette:    16 x RGBA8888 (then padding to 64)
  pages:      n_pages * 512*512/2 bytes (T4, low nibble first); each page has a
              white 4x4 block at 508,508 for pen rectangles
"""
from __future__ import annotations

import io
import struct

import numpy as np
from PIL import Image

from . import audio
from .totm import lang_art
from . import features
from .totm import roulette_art
from .totm import splash_logos

PAGE = 512
FLAG_TINT = 1          # only red/black: colour effects recolour it
# the package's music clips -> the data entries src/platform/music.c plays
MUSIC = {'music_menu': 'music_menu.ogg', 'music_gameplay': 'music_game.ogg', 'music_logo': 'music_logo.ogg'}
# names other versions use for the same sprite / sound (the engine's name
# first).  1.2.28: the shop's big powerup icons and coin pack have no prefix,
# the music banks are named per screen (assumed: Music_music the menu,
# Story_music the levels), the shop's tabs have no own art (assumed: drawn
# with the generic 9-sliced Button, pressed = Button_tap)
SPRITE_ALIASES = {'pw_Shield_big': ('Shield_big', 'powerup_shield'),
                  'pw_Coin_addict_big': ('Coin_addict_big', 'powerup_coinAddict'),
                  'pw_Freeze_big': ('Freeze_big', 'powerup_freeze'), 'pw_Magnet_big': ('Magnet_big', 'powerup_magnet'),
                  'pw_Score_booster': ('Score_booster', 'powerup_scoreBooster'),
                  'shop_FistfulOfCoins_0': ('FistfulOfCoins', 'shop_coins_pack_0'),
                  'ShopTabButton_disabled': ('Button',), 'ShopTabButton_normal': ('Button_tap',)}
SOUND_ALIASES = {'music_menu': ('Music_music',), 'music_gameplay': ('Story_music',)}
# A sprite or sound the APK has under none of its names is left out of the
# EBOOT and logged; the engine draws / plays nothing in its place.  Whole
# features (a menu button with its popup) are decided in features.py.


def _with_aliases(found: dict, want, aliases) -> dict:
    """{engine name: found[name or the first alias found]} for the wanted names"""
    out = {}
    for n in sorted(want):
        for a in (n, *aliases.get(n, ())):
            if a in found:
                out[n] = found[a]
                break
    return out


def _sound(fsb: dict, name: str):
    for a in (name, *SOUND_ALIASES.get(name, ())):
        if a in fsb:
            return fsb[a]
    return None


# original Android clips for the popups, effects and the arcade (src/totm/app.c play_sound)
SFX = ['Rescue_yes', 'Rescue_no', 'Game_over', 'Revive_2', '1_star', '2_star', '3_star',
       'PopUp', 'Wheel', 'Wheel_start', 'Wheel_stop', 'Spin_won', 'Roulette_win', 'Buy',
       'Shield', 'DoubleTap', 'Upgrade', 'Unlock', 'Button_2', 'Stage_unlock',
       'New_zone', 'New_zone_landing', 'Score_count', 'New_record', 'New_level_5', 'Start',
       'Coin_addict', 'Freeze_1', 'Magnet', 'Score_booster', 'Power_up_off',
       'Logo', 'Fade_zoom_1', 'Stone_start', 'Stone_stop', 'Locked_cube', 'Locked_cube_open',
       'Hedgehogfish_attack', 'Hedgehogfish_off', 'Snake_prestart', 'Snake_move', 'Snake_start',
       # the story stages' sounds (src/totm/app.c sound_map) and the default mask's move clip
       'Landing', 'Death', 'Win', 'Coin_1', 'Coin_3', 'Star_pick_up', 'Ice', 'Tramplin', 'Portal',
       'Bat_2', 'Spikesinwalls_on_off', 'Cannon', 'Platform', 'Monkey_in', 'Monkey_out',
       'Monkey_stone_drop', 'Rotator', 'MaskDefault']

# the APK sprites the screens draw (Unity sprite names, see research/)
APK_SPRITES = ({'Arcade_icon', 'Story_icon', 'Shop', 'shop_FistfulOfCoins_0',
    # the shop (ShopNode, research/webgl-shop-tree.txt)
    'Vertical_line', 'ShopTabButton_normal', 'ShopTabButton_disabled', 'Tab_Masks_icon',
    'Tab_Powerups_icon', 'pw_Shield_big', 'pw_Coin_addict_big', 'pw_Freeze_big', 'pw_Magnet_big',
    'pw_Score_booster', 'Powerup_upgrade_bar_empty', 'Powerup_upgrade_bar_full',
    # PopupSaveGame (revive) and PopupStageInfo (the shield offer)
    'Radial_bar', 'Close', 'Shield', 'Circle', 'Star_big_1', 'Star_big_2',
    'Shield_medium', 'AllDotsIndicator', 'Coin_icon',
    # PopupStageResults (cell_dots: DotsProgress bar, prizeSprites)
    'Progress_bar', 'Progress_bar_back', 'Bonus_Coin', 'Bonus_Shield', 'Bonus_Spin',
    # PopupPause
    'Icon_music_on', 'Icon_music_off', 'Icon_sound_on', 'Icon_sound_off', 'Exit', 'Restart', 'Play'} | {'GameOver_%d' % i for i in range(1, 12)} | {'Revive_%d' % i for i in range(1, 9)}
    | {'Revive_pop_%d' % i for i in range(1, 6)} | {'Give_up_%d' % i for i in range(1, 13)}
    # StageStarEffect (StageStarController.sprites, 30 fps) on the win popup
    | {'Star_get_%d' % i for i in range(1, 11)}
    # StarsEffect behind PopupStageResults (StarsEffectController's
    # prefabs Star_1/Star_2/Star_3, SpriteEffect frames)
    | {'Star_1_%d' % i for i in range(1, 5)} | {'Star_2_%d' % i for i in range(1, 6)}
    | {'Star_3_1'}
    # ArcadeNode (the arcade tab) and the arcade run's start gates
    # (GatesController: Gates_1..14 closing, Torch_1..4 burning)
    | {'score_separator'} | {'Gates_%d' % i for i in range(1, 15)}
    | {'Torch_%d' % i for i in range(1, 5)}
    # gameplay effects (ShieldEffect, PowerupPickEffect, IceDestroyEffect,
    # PlayerLandingEffect, PlayerDeathEffect)
    | {'Shield_fx_1', 'Shield_fx_2'} | {'Power_pick_%d' % i for i in range(1, 6)}
    | {'Ice_dest_%d' % i for i in range(1, 5)}
    | {'Landing_%d' % i for i in range(1, 7)} | {'Hero_death_%d' % i for i in range(1, 11)}
    # arcade pickups (Dot, Coin, Star, Exit, Ice/ZoneExit prefabs and
    # DotPickEffect/CoinPickEffect)
    | {'Dot_game', 'Ice'} | {'Coin_%d' % i for i in range(1, 5)}
    | {'Star_anim_%d' % i for i in range(1, 5)} | {'Exit_%d' % i for i in range(1, 4)}
    | {'Dot_pick_%d' % i for i in range(1, 4)} | {'Coin_pick_%d' % i for i in range(1, 5)}
    # Portal (PortalController) and PortalEnterEffect
    | {'Portal_%d' % i for i in range(2, 12)} | {'Portal_enter_%d' % i for i in range(1, 8)}
    # Cannon (CannonController: Cannon_1 idle, Cannon_2 shooting),
    # its Bullet (Cannon_bolid), CannonAttackEffect and BulletBangEffect
    | {'Cannon_1', 'Cannon_2', 'Cannon_bolid'}
    # Fish (FishController: fish_hedgehog_1..4 idle, attack_0/2/3/4/5)
    | {'fish_hedgehog_%d' % i for i in range(1, 5)}
    | {'fish_hedgehog_attack_%d' % i for i in (0, 2, 3, 4, 5)}
    | {'Cannon_%s_%d' % (n, i) for n in ('attack', 'bang') for i in range(1, 5)}
    # Snake (SnakeController: the 300x48 body strip cut 12 px a part)
    # and SnakeExitEffect (Snake_exit_1..6; the lines run across only)
    | {'Snake'} | {'Snake_exit_%d' % i for i in range(1, 7)}
    # Monkey (MonkeyController: Monkey_idle_1..8 / Monkey_no_rock_1..8) and Rock
    | {'Monkey_idle_%d' % i for i in range(1, 9)} | {'Monkey_no_rock_%d' % i for i in range(1, 9)} | {'Rock'}
    # SpikesM (SpikesMController: the moving trap's three frames)
    | {'M_Spikes_attack_%d' % i for i in range(1, 4)}
    | {'Teeth_%d' % i for i in range(1, 7)}
    # Spikes / MSpikes (WallController.UpdateSprites' quadrants)
    | {'%s_%s' % (b, q) for b in ('Corner_spikes', 'Corner_M_spikes', '1_Inner')
       for q in ('u_l', 'u_r', 'd_l', 'd_r')}
    | {'%s_%s' % (b, q) for b in ('Spikes', 'M_Spikes') for q in 'ulrd'}
    # the walls (the same quadrants): styles 1..5 with their variants
    # (corners 4/1/1/1/1, edges 4/2/2/1/1) and the bonus wall (Secret_*)
    | {'%d_Corner_%s_%d' % (s, q, k) for s, n in ((1, 4), (2, 1), (3, 1), (4, 1), (5, 1))
       for q in ('u_l', 'u_r', 'd_l', 'd_r') for k in range(1, n + 1)}
    | {'%d_Wall_%s_%d' % (s, q, k) for s, n in ((1, 4), (2, 2), (3, 2), (4, 1), (5, 1))
       for q in 'ulrd' for k in range(1, n + 1)}
    | {'%d_Inner_%s' % (s, q) for s in range(2, 6) for q in ('u_l', 'u_r', 'd_l', 'd_r')}
    | {'Secret_%s' % q for q in ('Corner_u_l', 'Corner_u_r', 'Corner_d_l', 'Corner_d_r',
                                 'Inner_u_l', 'Inner_u_r', 'Inner_d_l', 'u', 'l', 'r', 'd')}
    # tile 114 (bonusWheelsPrefab: WallController's four quadrants are Wheel_1)
    | {'Wheel_1'}
    # Bat (BatController: Bat_1..5)
    | {'Bat_%d' % i for i in range(1, 6)}
    # wall switches (WallSwitcherController: wall_switcher_0..3,
    # WallSwitchController: wall_switch_0..5)
    | {'wall_switcher_%d' % i for i in range(4)} | {'wall_switch_%d' % i for i in range(6)}
    # TimerWall (TimerWallController spriteIdle Timer_wall_0, sprites Timer_wall_1..10;
    # without them the engine draws the timer wall as a wall)
    | {'Timer_wall_%d' % i for i in range(11)}
    # ScreenMain BlockHeader (LevelProgress, BtnMissions) and PopupMissions
    | {'Exp_bar', 'Exp_bar_back', 'Missions_icon', 'Settings_button', 'Pause_button', 'Freeze', 'Magnet', 'Coin_addict_1', 'Mission_1_Map_1', 'Mission_2_Arcade_1',
       'Mission_3_Dots', 'Mission_4_Stars', 'Mission_5_Map_2', 'Mission_6_Map_3',
       'Mission_7_Arcade_2', 'Mission_8_Spin', 'Eagle', 'Pop_up_new_level',
       # ScreenHud BlockTop: MaskTop (the dithered black top band) and block_stars
       'Mask_top', 'Star_small',
       # ScrollLevels (the story map: ButtonArcadeLevelController's
       # sprites, ImgActive, NodeComingSoon's frame, StageUnlockEffect)
       'Button_tap', 'Map_selected', 'Map_selected_tap', 'Lock_icon',
       'Coming_soon_frame_vert', 'Coming_soon_frame_horiz',
       *('stage_unlock_%d' % i for i in range(1, 9)),
       # ScreenHud PowerupNameBg (the powerup's name banner)
       'Powerup_text_back',
       # GameHudController's NodeBars icon for the score booster
       'Scores',
       # arcade objects: BonusDoor (IceController) and the powerups
       # (PowerupController sprites, PowerupEffect P_effect_1..4)
       'Secret_room_1',
       # Rotor (RotorController: its child RotorIcon)
       'Rotor_1',
       # Trampoline (TrampolineController.sprites: rest, bounce 1, bounce 2)
       'Tramplin_1', 'Tramplin_2', 'Tramplin_3',
       # moving platform bricks (PlatformController.sprites)
       'Platform_1', 'Platform_2', 'Platform_3',
       # light ball (LightBallController: rest sprite, then the awake loop)
       'lightning', 'lightning_1', 'lightning_2', 'lightning_3'}
    | {'%s_%d' % (n, i) for n in ('Freeze', 'Magnet', 'Coin_addict', 'Scores', 'P_effect') for i in range(1, 5)})
# ScreenLogo (LogoScreenController): tight-packed sprites kept at their place
# in the rect; PopupNewLevel's animation_eagle frames
TITLE_SPRITES = ({'Tower_%d' % i for i in range(1, 9)} | {'Ship_%d' % i for i in range(1, 17)}
                 | {'new_level_%d' % i for i in range(1, 15)}
                 | {'Logo_reveal_%d' % i for i in range(1, 14)}
                 | {'Cloud_1', 'Cloud_2', 'Cloud_3', 'Tower_top', 'Shelzy'})

# palette of the 4-bit pages; pure red art stored white for the colour effects
PAL = [(0, 0, 0, 0), (255, 255, 255, 255), (0, 0, 0, 255), (215, 0, 255, 255),
       (153, 0, 204, 255), (255, 246, 0, 255), (255, 245, 0, 255), (255, 250, 0, 255)]
REMAP = {(255, 0, 0): 1, (229, 0, 0): 1, (255, 255, 255): 1}


# a colour this far (squared RGB distance) from every palette colour gets its
# own CLUT entry (_art_palette); (250, 250, 250) next to white does not
FAR = 3 * 24 ** 2
ART_MIN_TEXELS = 16


def _art_palette(images, log) -> list:
    """PAL plus the art's own colours the fixed palette has no entry for (the
    spider mask's red 255,12,0 went to the purple 153,0,204), most used first,
    in the 16-entry CLUT's free slots"""
    known = np.array([p[:3] for p in PAL[1:]], dtype=np.int32)
    counts = {}
    for im in images:
        px = np.asarray(im.convert('RGBA'), dtype=np.int32).reshape(-1, 4)
        px = px[px[:, 3] >= 128][:, :3]
        if not len(px):
            continue
        far = ((px[:, None, :] - known[None, :, :]) ** 2).sum(axis=2).min(axis=1) > FAR
        for rgb in REMAP:                  # exact REMAP colours are stored white, not their own entry
            far &= ~((px[:, 0] == rgb[0]) & (px[:, 1] == rgb[1]) & (px[:, 2] == rgb[2]))
        cols, n = np.unique(px[far], axis=0, return_counts=True)
        for c, k in zip(map(tuple, cols.tolist()), n.tolist()):
            counts[c] = counts.get(c, 0) + k
    pal = list(PAL)
    for c, n in sorted(counts.items(), key=lambda kv: (-kv[1], kv[0])):
        if n < ART_MIN_TEXELS:
            break
        if any(sum((a - b) ** 2 for a, b in zip(c, p[:3])) <= FAR for p in pal[len(PAL):]):
            continue
        if len(pal) == 16:
            log(f'art colour {c} ({n} texels): no CLUT entry left, drawn as the nearest')
            continue
        pal.append((*c, 255))
    if len(pal) > len(PAL):
        log('art colours added to the palette: ' + ', '.join(str(p[:3]) for p in pal[len(PAL):]))
    return pal


def _index_image(im: Image.Image, palette=PAL) -> bytes:
    """RGBA -> palette indices (nearest colour, transparent 0)"""
    px = np.asarray(im.convert('RGBA'), dtype=np.int32).reshape(-1, 4)
    pal = np.array([p[:3] for p in palette[1:]], dtype=np.int32)
    d = ((px[:, None, :3] - pal[None, :, :]) ** 2).sum(axis=2)
    idx = d.argmin(axis=1) + 1
    for rgb, v in REMAP.items():
        idx[(px[:, 0] == rgb[0]) & (px[:, 1] == rgb[1]) & (px[:, 2] == rgb[2])] = v
    idx[px[:, 3] < 128] = 0
    return idx.astype(np.uint8).tobytes()


def _tint_flag(im: Image.Image, colours) -> int:
    px = np.asarray(im.convert('RGBA')).reshape(-1, 4)
    opaque = {tuple(p[:3]) for p in px[px[:, 3] >= 128]}
    return FLAG_TINT if opaque <= colours else 0


def _apk_sprites(env, log, on=None):
    """(name, RGBA image, left, top, texels a unit) of the APK sprites, and the
    full-colour splash logos {name: (w, h, tw, th, ABGR words)}.  The sprites
    of the features that are off (features.py) are left out."""
    items = []
    skip, tskip = features.left_out(on or features.all_on())
    want, twant = APK_SPRITES - skip, TITLE_SPRITES - tskip
    if skip | tskip:
        log(f'left out: {len(skip | tskip)} sprites of the features this APK does not have')
    spr = _with_aliases(roulette_art._sprites(env, want | {a for n in want for a in SPRITE_ALIASES.get(n, ())}),
                        want, SPRITE_ALIASES)
    missing = want - set(spr)
    if missing:
        log(f'left out: {len(missing)} sprites this APK does not have: ' + ', '.join(sorted(missing)))
    for name, im in spr.items():
        items.append((name, im, -(im.width // 2), -(im.height // 2), 1))
    tim = roulette_art._sprites(env, twant)
    tmissing = twant - set(tim)
    for o in env.objects:
        if o.type.name != 'Sprite' or o.peek_name() not in tim:
            continue
        d = o.read()
        im = tim.pop(d.m_Name)
        if d.m_Name == 'Shelzy':            # scale 0.5: grid-fitted to 33 px, white
            im = splash_logos.shelzy(im)
            items.append((d.m_Name, im, -(im.width // 2), -(im.height // 2), 1))
            continue
        off, r = d.m_RD.textureRectOffset, d.m_Rect
        items.append((d.m_Name, im, round(off.x - r.width / 2), round(r.height / 2 - off.y - im.height), 1))
    if tim:     # named but not a Sprite object read above
        raise ValueError('APK title sprites unreadable: ' + ', '.join(sorted(tim)))
    if tmissing:
        log('left out: title sprites this APK does not have: ' + ', '.join(sorted(tmissing)))
    # the title's water (intro_water_01..04, 496 x 52, drawn stretched into a
    # 526 x 41 rect): the APK's Water_1..4 (198 x 41) repeated across
    water = roulette_art._sprites(env, {'Water_%d' % i for i in range(1, 5)})
    if len(water) < 4:
        log('left out: the title water (this APK has no Water_1..4)')
        water = {}
    for i in range(1, 5) if water else ():
        tile = water['Water_%d' % i].convert('RGBA')
        strip = Image.new('RGBA', (496, tile.height), (0, 0, 0, 0))
        for x in range(0, 496, tile.width):
            strip.paste(tile, (x, 0))
        strip = strip.resize((496, 52), Image.NEAREST)
        items.append(('intro_water_0%d' % i, strip, -248, -26, 1))
    images = splash_images(env)
    log(f'APK: {len(items)} sprites, {len(images)} logos')
    return items, images


def splash_images(env) -> dict:
    """SplashScreen: LogoPG and LogoHM grid-fitted onto PSP pixels in colour,
    sized like the canvas shows them (1370 x 2436 matched to 272 px); the same
    canvas in TotM and Color. {name: (w, h, tw, th, ABGR words)} for _tables"""
    images = {}
    sprites = {o.peek_name(): o for o in env.objects if o.type.name == 'Sprite' and o.peek_name() in ('LogoHM', 'LogoPG')}
    if len(sprites) < 2:
        raise ValueError('splash logos missing: ' + ', '.join(sorted({'LogoHM', 'LogoPG'} - set(sprites))))
    hm, pg = sprites['LogoHM'].read(), sprites['LogoPG'].read()
    r, off, tex = hm.m_Rect, hm.m_RD.textureRectOffset, hm.image.convert('RGBA')
    full = Image.new('RGBA', (int(r.width), int(r.height)), (0, 0, 0, 0))
    full.paste(tex, (round(off.x), round(r.height - off.y - tex.height)))
    k = 272.0 / 2436
    for name, src in (('LogoPG', pg.image.convert('RGBA')), ('LogoHM', full)):
        iw, ih, rows = splash_logos.fit_logo(src, k)
        tw = 1 << (iw - 1).bit_length()
        th = 1 << (ih - 1).bit_length()
        words = np.zeros(tw * th, dtype='<u4')
        for y in range(ih):
            for x in range(iw):
                cr, cg, cb, ca = rows[y][x]
                words[y * tw + x] = ca << 24 | cb << 16 | cg << 8 | cr
        images[name] = (iw, ih, tw, th, words.tobytes())
    return images


def _mask_sprites(env, art: dict, log):
    """Every mask's animation frames (MaskData sprite lists), under the
    engine's names, placed by the sprite's pivot like Unity draws them."""
    by_sprite = {}
    for entry, sprite in art.items():
        by_sprite.setdefault(sprite, []).append(entry)
    items = []
    for o in env.objects:
        if o.type.name != 'Sprite' or o.peek_name() not in by_sprite:
            continue
        d = o.read()
        im = d.image.convert('RGBA')
        r, off, piv = d.m_Rect, d.m_RD.textureRectOffset, d.m_Pivot
        x0 = round(off.x - r.width * piv.x)
        y0 = round(r.height * piv.y - off.y - im.height)
        for entry in by_sprite.pop(d.m_Name):
            items.append((entry, im, x0, y0, 1))
    if by_sprite:
        raise ValueError('APK mask sprites missing: ' + ', '.join(sorted(by_sprite)[:8]))
    log(f'APK: {len(items)} mask frames')
    return items


def _pack_res(apk_items, log, art_colours=False):
    """the res.pak entry; art_colours: give the art's colours missing from PAL
    their own CLUT entries (_art_palette)"""
    palette = _art_palette([it[1] for it in apk_items], log) if art_colours else PAL
    items = []   # [name, indices, w, h, left, top, flags, res, page, x, y]
    for name, im, left, top, res in apk_items:
        im = im.convert('RGBA')
        items.append([name, _index_image(im, palette), im.width, im.height, left, top,
                      _tint_flag(im, {(255, 255, 255), (0, 0, 0)}), res, 0, 0, 0])

    # shelf packing: same-stem names together, tall first, then by name
    # (the name tie-break keeps the layout independent of discovery order)
    order = sorted(range(len(items)),
                   key=lambda i: (items[i][0].rstrip('0123456789-'), -items[i][3], items[i][0]))
    pages, cache = [], {}
    x = y = shelf = 0
    for i in order:
        it = items[i]
        key = it[1] + struct.pack('<HH', it[2], it[3])
        if key in cache:
            it[8:11] = cache[key]
            continue
        w, h = it[2], it[3]
        if not pages or x + w > PAGE:
            x, y, shelf = 0, y + shelf, 0
        if not pages or y + h > PAGE - 4:
            pages.append(bytearray(PAGE * PAGE))
            x = y = shelf = 0
        pg = pages[-1]
        for row in range(h):
            pg[(y + row) * PAGE + x:(y + row) * PAGE + x + w] = it[1][row * w:(row + 1) * w]
        it[8:11] = cache[key] = [len(pages) - 1, x, y]
        x += w + 2
        shelf = max(shelf, h + 2)
    for pg in pages:                       # a white block for pen rectangles
        for row in range(PAGE - 4, PAGE):
            pg[row * PAGE + PAGE - 4:row * PAGE + PAGE] = b'\x01' * 4

    items.sort(key=lambda it: it[0])       # entry table in name order, independent of discovery order
    blob = bytearray(b'RESPAK3\0')
    blob += struct.pack('<II', len(items), len(pages))
    for name, _, w, h, left, top, flags, res, page, px, py in items:
        blob += struct.pack('<40sBBBBHHHHhh', name.encode('utf-8')[:39], 0, page, flags, res,
                            px, py, w, h, left, top)
    while len(blob) % 64:                  # the GE wants the CLUT 16-byte aligned
        blob += b'\0'
    for r, g, b, a in palette + [(0, 0, 0, 0)] * (16 - len(palette)):
        blob += struct.pack('<BBBB', r, g, b, a)
    while len(blob) % 64:
        blob += b'\0'
    for pg in pages:                       # PSP T4: the low nibble is the left texel
        a = np.frombuffer(bytes(pg), dtype=np.uint8)
        blob += ((a[0::2] & 15) | ((a[1::2] & 15) << 4)).astype(np.uint8).tobytes()
    log(f'art: {len(items)} entries in {len(pages)} pages')
    return bytes(blob)


class _Writer:
    """the "tables" entry: u32 values, strings as u32 length + bytes + NUL
    padded to 4 (0xffffffff = NULL), big arrays appended 16-aligned at the end"""

    def __init__(self, magic: bytes):
        self.head = bytearray(magic)
        self.tail = []

    def u32(self, v: int):
        self.head += struct.pack('<I', v)

    def str(self, s):
        if s is None:
            self.u32(0xffffffff)
            return
        b = s.encode('utf-8')
        if b'\0' in b:
            raise ValueError('NUL in string')
        self.u32(len(b))
        self.head += b + b'\0' * (4 - len(b) % 4)

    def blob(self, data: bytes):
        """reserve a u32 offset to data, filled in by finish()"""
        self.tail.append((len(self.head), data))
        self.u32(0)

    def finish(self) -> bytes:
        out = self.head
        for at, data in self.tail:
            while len(out) % 16:
                out += b'\0'
            struct.pack_into('<I', out, at, len(out))
            out += data
        return bytes(out)


def _tables(glyph_adv, lang_codes, str_keys, str_table, images) -> bytes:
    w = _Writer(b'TBL2')
    w.u32(len(glyph_adv))
    for k in sorted(glyph_adv):
        w.u32(k)
        w.u32(glyph_adv[k])
    w.u32(len(lang_codes))
    for code in lang_codes:
        w.str(code)
    w.u32(len(str_keys))
    for k in str_keys:
        w.str(k)
    for code in lang_codes:
        for v in str_table[code]:
            w.str(v)
    w.u32(len(images))
    for name, (iw, ih, tw, th, words) in sorted(images.items()):
        w.str(name)
        for v in (iw, ih, tw, th):
            w.u32(v)
        w.blob(words)
    return w.finish()


def _sfx(clips) -> bytes:
    w = _Writer(b'SFX1')
    w.u32(len(clips))
    for name, pcm in clips:
        w.str(name)
        w.u32(len(pcm) // 2)
        w.blob(pcm)
    return w.finish()


def build(env, fsb: dict, log=print, on=None, mask_art=None, mask_clips=(), fan_translations=False) -> dict:
    """env: the APK's UnityPy environment;
    fsb: {clip name: FSB bank bytes} of the APK's audio; mask_art: {entry:
    Unity sprite} of every mask frame (economy.mask_art_names); mask_clips:
    the masks' move clips (economy.mask_clips). -> {entry: bytes}"""
    apk_items, hm_adv = roulette_art.build(env)
    lang_items, glyph_adv, lang_codes, str_keys, str_table = lang_art.build(env, fan_translations)
    apk_items += lang_items
    for code, a in enumerate(hm_adv):
        if a:
            glyph_adv[code] = a
    sprites, images = _apk_sprites(env, log, on)
    apk_items += sprites
    apk_items += _mask_sprites(env, mask_art or {}, log)
    res = _pack_res(apk_items, log, art_colours=True)
    clips = []
    # every mask's move clip (MaskData.jumpAudio), after the required ones
    lacking = []
    for name in SFX + sorted(set(mask_clips) - set(SFX)):
        bank = _sound(fsb, name)
        if bank is None:
            lacking.append(name)
            continue
        data = audio.to_s16(audio.decode_fsb(bank))
        while len(data) >= 2 and data[-2:] == b'\0\0':   # trailing silence (Start: 2 s of it)
            data = data[:-2]
        clips.append((name, data))
    music = {}
    for name, entry in MUSIC.items():
        bank = _sound(fsb, name)
        if bank is None:
            lacking.append(name)
            continue
        music[entry] = audio.to_ogg(audio.decode_fsb(bank))
    if lacking:
        log(f'left out: {len(lacking)} sounds this APK does not have: ' + ', '.join(lacking))
    log(f'languages: {", ".join(lang_codes)}; {len(clips)} APK sounds')
    out = {'res.pak': res, 'tables': _tables(glyph_adv, lang_codes, str_keys, str_table, images),
           'sfx': _sfx(clips)}
    out.update(music)
    return out


YELLOW = (255, 246, 0, 255)


def icon(env) -> bytes:
    """ICON0 (144 x 80): the game's "TOMB OF THE MASK" logo (Logo_reveal_13,
    white with a black outline) in the game's yellow, centred on black"""
    spr = roulette_art._sprites(env, {'Logo_reveal_13'})
    if 'Logo_reveal_13' not in spr:
        raise ValueError('APK sprite missing: Logo_reveal_13')
    logo = spr['Logo_reveal_13'].convert('RGBA')
    px = np.asarray(logo).copy()
    white = (px[:, :, 3] >= 128) & (px[:, :, :3].min(axis=2) >= 128)
    px[white] = YELLOW
    logo = Image.fromarray(px, 'RGBA')
    canvas = Image.new('RGBA', (144, 80), (0, 0, 0, 255))
    canvas.alpha_composite(logo, ((144 - logo.width) // 2, (80 - logo.height) // 2))
    out = io.BytesIO()
    canvas.save(out, 'PNG', optimize=True)
    return out.getvalue()
