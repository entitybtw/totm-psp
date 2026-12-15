"""Tomb of the Mask: Color — the user's XAPK -> the Color engine's data entries.

Inputs are the user's own files; nothing here is written to the source tree.
Formats and the code facts behind them: docs/research/color-format.md.

Entries (container: container.py, same TOTMDAT1 as the first game):
  levels          the package's compiled `levels` TextAsset, checked: stage
                  records 1.1, 1.2, ..., n.3, each u8 lava speed, u8 width,
                  u8 height, width*height x u8 LevelTileType, row-major
  palettes        "CPAL" u32 n, n x (main, sub) RGBA8888 u32 (GameController
                  mainColors / subColors; palette = level % n), then yellow,
                  green and freeze RGBA8888 u32
  masks           "CMSK" u32 n, per mask: u32 frames for idle, run, jump,
                  long_jump, arrive (economy.MASK_ANIMS order), then the jump
                  clip's name (assets._Writer string); frames are the res.pak
                  entries mask<i>_<anim><k>
  res.pak         the atlas sprites (white/black art, tinted at run time) in
                  assets' RESPAK3 layout, placed by their Unity pivot
  font            "CFNT": the package's hm_pxl_01 font baked to a white
                  atlas + glyph table (_font)
  ui              "CUI1": the HUD / revive labels from the package's own
                  scenes (UI_TEXTS), English as the game ships them
  sfx             every non-music clip (SFX1, 22050 Hz mono s16)
  music_game.ogg  Story_music; music_logo.ogg: the logo jingle

Left out on purpose (docs/research/color-format.md "Not ported"): everything
built for ads, in-app purchases and the subscription, and the phone-only
screens (rate us, notifications, vibration, consent).
"""
from __future__ import annotations

import io
import json
import os
import re
import struct

import totm_builder

from .. import assets
from .. import audio
from ..totm import economy
from ..totm import lang_art

N_PALETTES = 13
# the package's ten UI languages, in TotM 1.15.1's settings order; uk is the
# project's own fan translation (color_strings.json), added only when asked
LANGS = ['en', 'de', 'es', 'fr', 'it', 'pt', 'ru', 'ja', 'ko', 'zh-CHT']
COLOR_STRINGS = os.path.join(os.path.dirname(os.path.abspath(totm_builder.__file__)), 'color_strings.json')
# the ad / purchase / subscription art the game's UI uses (ReviveCanvas
# btnContinueVideo, GameCanvas btnSkipLevel and btnShop, ShopCanvas,
# OfferCanvas, the subscription popups, CanvasAdsController); never packed
AD_SPRITES = frozenset({'Video_small', 'Shop_button', 'No_ads', 'No_ads_small', 'Icon_remove_ads',
                        'icon_coin_x2', 'Chest_big', 'icon_insta'})
AD_PREFIXES = ('sbscr_', 'sub_ill_', 'btn_banner_close')
# phone-only screens (RateUsCanvas, SettingsCanvas btnNotif / btnVibro)
PHONE_SPRITES = frozenset({'Pop_up_rate', 'Pop_up_rate_icon', 'icon_notif_on', 'icon_notif_off',
                           'icon_vibro_on', 'icon_vibro_off'} | {'Star_big_%d' % i for i in (1, 2)})
MASK_FRAME = re.compile(r'\d+_Char_')     # every mask's frames: packed per MaskData instead
SFX_MUSIC = {'Story_music': 'music_game.ogg', 'Logo': 'music_logo.ogg'}


def is_ad(name: str) -> bool:
    return name in AD_SPRITES or name.startswith(AD_PREFIXES)


def check_levels(raw: bytes) -> int:
    """the number of levels (three stages each) in the `levels` TextAsset"""
    p = n = 0
    while p < len(raw):
        if p + 3 > len(raw):
            raise ValueError(f'levels: truncated record header at {p}')
        w, h = raw[p + 1], raw[p + 2]
        if not (1 <= w <= 64 and 1 <= h <= 64):
            raise ValueError(f'levels: stage {n}: bad size {w}x{h}')
        p += 3 + w * h
        n += 1
    if p != len(raw):
        raise ValueError(f'levels: stage {n - 1} runs past the end')
    if not n or n % 3:
        raise ValueError(f'levels: {n} stages, not whole levels of three')
    return n // 3


def _rgba(c) -> int:
    v = [round(min(max(x, 0.0), 1.0) * 255) for x in c]
    return v[0] | v[1] << 8 | v[2] << 16 | v[3] << 24


def palettes(gc: dict) -> bytes:
    main, sub = gc['mainColors'], gc['subColors']
    if len(main) != len(sub) or not main:
        raise ValueError(f'palettes: {len(main)} main and {len(sub)} sub colours')
    out = bytearray(b'CPAL' + struct.pack('<I', len(main)))
    for m, s in zip(main, sub):
        out += struct.pack('<II', _rgba(m), _rgba(s))
    for k in ('_yellowColor', '_greenColor', '_freezeColor'):
        out += struct.pack('<I', _rgba(gc[k]))
    return bytes(out)


def _unity(apk):
    """(GameController fields, [(sprite lists by anim, jump clip)] of MaskData) of the XAPK"""
    from ..il2cpp import consts as ic
    from ..il2cpp import methods as im
    from ..il2cpp import serial as iser
    from ..totm.unity import extract_unity
    schema = iser.Schema(ic.Image(*im.load_pair(apk)))
    classes = ('GameController', 'GameSettings', 'LevelCompletedBlockController')
    found = iser.find_monobehaviours(extract_unity(apk), set(classes))
    for cls in classes:
        if len(found.get(cls, [])) != 1:
            raise ValueError(f'{cls}: {len(found.get(cls, []))} objects in the Unity data')
    _, raw, _ = found['GameController'][0]
    gc = iser.read_monobehaviour(schema, raw, 'GameController')[1]
    _, raw, owner = found['GameSettings'][0]
    masks = []
    for d in iser.read_monobehaviour(schema, raw, 'GameSettings')[1]['_masksDataList']:
        frames = {a: [economy._ref_name(owner, p, 'Sprite') for p in d[f]] for a, f in economy.MASK_ANIMS}
        masks.append((frames, economy._ref_name(owner, d['jumpAudio'], 'AudioClip')))
    _, raw, _ = found['LevelCompletedBlockController'][0]
    congrats = list(iser.read_monobehaviour(schema, raw, 'LevelCompletedBlockController')[1]['textsCongrats'])
    if not congrats or not all(isinstance(t, str) and t for t in congrats):
        raise ValueError('LevelCompletedBlockController.textsCongrats unreadable')
    return gc, masks, congrats


def _masks_entry(masks) -> bytes:
    w = assets._Writer(b'CMSK')
    w.u32(len(masks))
    for frames, clip in masks:
        for a, _ in economy.MASK_ANIMS:
            w.u32(len(frames[a]))
        w.str(clip)
    return w.finish()


def load_strings(fan: bool = False) -> dict:
    """{code: {name_key, name, strings}} from color_strings.json: English
    (the package's own) always, plus every other language as the project's
    fan translations when asked."""
    with open(COLOR_STRINGS, encoding='utf-8') as f:
        data = json.load(f)
    langs = data.get('languages')
    if not isinstance(langs, dict):
        raise ValueError(f'{COLOR_STRINGS}: missing languages')
    for code in LANGS:
        if code not in langs:
            raise ValueError(f'{COLOR_STRINGS}: missing language {code}')
    if not isinstance(langs['en'], dict) or not isinstance(langs['en'].get('strings'), dict):
        raise ValueError(f'{COLOR_STRINGS}: bad language entry en')
    keys = set(langs['en']['strings'])
    if not keys:
        raise ValueError(f'{COLOR_STRINGS}: no strings')
    name_keys = set()
    for code, entry in langs.items():
        if not isinstance(entry, dict) or not isinstance(entry.get('name_key'), str) \
                or not entry['name_key'] or not isinstance(entry.get('name'), str) or not entry['name'] \
                or not isinstance(entry.get('strings'), dict):
            raise ValueError(f'{COLOR_STRINGS}: bad language entry {code!r}')
        if entry['name_key'] in name_keys:
            raise ValueError(f'{COLOR_STRINGS}: duplicate language name key {entry["name_key"]}')
        name_keys.add(entry['name_key'])
        if set(entry['strings']) != keys:
            raise ValueError(f'{COLOR_STRINGS}: {code} keys differ from en')
        if not all(isinstance(k, str) and k and isinstance(v, str) and v
                   for k, v in entry['strings'].items()):
            raise ValueError(f'{COLOR_STRINGS}: bad string in {code}')
    # the Color package ships English only: every other language is a fan translation
    selected = ['en']
    if fan:
        selected += [c for c in LANGS if c != 'en'] + sorted(c for c in langs if c not in LANGS)
    return {code: langs[code] for code in selected}


def _string_table(strings: dict):
    """(language codes, sorted keys, {code: [string or None per key]}) for
    assets._tables; each language's own name is in every row (lang_name)"""
    codes = list(strings)
    names = {entry['name_key']: entry['name'] for entry in strings.values()}
    keys = sorted(set(strings['en']['strings']) | set(names))
    table = {}
    for code in codes:
        row = dict(strings[code]['strings'])
        row.update(names)
        table[code] = [row.get(k) for k in keys]
    return codes, keys, table


def _font(env, table) -> bytes:
    """"CFNT" u32 n, w, h, ascent, cap, line, offset of n x 16-byte glyphs
    (u32 cp; u16 x, y, w, h; i8 ox; u8 oy, adv, pad), offset of the w x h RGBA atlas:
    the package's own hm_pxl_01 font (64 px, 8-texel strokes) baked a texel a canvas unit
    at size 8: a size-8 label is gfx_text scale 1, size 16 scale 2 (src/color/hud.c).
    The table's other characters (CJK from the package's ch/kr fonts, Ukrainian
    from the project's own 5 px glyphs) are packed under the base rows."""
    from ..totm.font import add_glyphs, extract_font
    font = extract_font(env, scale=8)
    if font is None:
        raise ValueError('the package has no hm_pxl_01-Regular font')
    atlas, glyphs, (ascent, cap, line) = font
    base = {g[0] for g in glyphs}
    need = {ord(c) for row in table.values() for s in row if s for c in s if c != '\n'}
    extra = {}
    uk = lang_art._uk_glyphs()
    for cp in need - base:
        if cp in uk:
            extra[cp] = uk[cp]
    rest = need - base - set(extra)
    missing = []
    if rest:
        ch = lang_art.font_codes(env, 'hm_pxl_01_ch-Regular')
        kr = lang_art.font_codes(env, 'hm_pxl_01_kr-Regular')
        ch_codes, kr_codes = set(), set()
        for cp in rest:
            if 0xac00 <= cp <= 0xd7a3 or 0x3130 <= cp <= 0x318f:
                if cp in kr:
                    kr_codes.add(cp)
            elif cp in ch:
                ch_codes.add(cp)
            elif cp in kr:
                kr_codes.add(cp)
            else:
                missing.append(cp)
        if missing:
            raise ValueError('Color strings need glyphs the fonts lack: ' +
                             ', '.join(f'U+{cp:04X} ({chr(cp)})' for cp in sorted(missing)))
        if ch_codes:
            extra.update(lang_art.font_glyphs(env, 'hm_pxl_01_ch-Regular', ch_codes,
                                              lang_art.CJK_TEXELS, 3))
        if kr_codes:
            extra.update(lang_art.font_glyphs(env, 'hm_pxl_01_kr-Regular', kr_codes,
                                              lang_art.CJK_TEXELS, 3))
    glyphs = add_glyphs(atlas, glyphs, extra)
    w = assets._Writer(b'CFNT')
    for v in (len(glyphs), atlas.size[0], atlas.size[1], ascent, cap, line):
        w.u32(v)
    w.blob(b''.join(struct.pack('<IHHHHbBBx', *g) for g in glyphs))
    w.blob(atlas.tobytes())
    return w.finish()


# the UI labels the port draws: (GameObject, parent[, root canvas]) -> their
# Text in the package's own scenes (GameCanvas, ReviveCanvas, SettingsCanvas);
# order = the "ui" entry's. The root tells apart same-named labels (lblSettings
# is also the shop popup's header).
UI_TEXTS = (('lblLevel', 'content'),        # "LEVEL 1": the number is cut, the game appends its own
            ('lblCompleted', 'levelCompletedBlock'), ('lblCongrats', 'levelCompletedBlock'),
            ('label', 'btnTapToNext'), ('lblRevive', 'content'), ('coinsBlock', 'content'),
            ('lblSettings', 'content', 'SettingsCanvas'),
            ('lblLogo', 'gameLogoBlock'))       # "COLOR" under the logo (GameLogoController)
# lblSwipeToPlay is a touch prompt: not read; the engine shows its own D-pad prompt (hud.c PSP_PLAY)


def _ui_text_value(raw: bytes) -> str:
    """m_Text of a serialized UnityEngine.UI.Text (Unity 2019.4+ layout:
    MonoBehaviour header, Graphic, then Text's m_FontData and m_Text)"""
    p = 0

    def take(fmt):
        nonlocal p
        v = struct.unpack_from(fmt, raw, p)
        p += struct.calcsize(fmt)
        return v

    def align():
        nonlocal p
        p = (p + 3) & ~3

    def string():
        nonlocal p
        n, = take('<i')
        if not 0 <= n <= len(raw) - p:
            raise ValueError('bad string')
        s = raw[p:p + n].decode('utf-8')
        p += n
        align()
        return s

    take('<iq'); take('<B'); align(); take('<iq'); string()        # GameObject, m_Enabled, m_Script, m_Name
    take('<iq'); take('<4f'); take('<B'); align(); take('<4f')     # m_Material, m_Color, m_RaycastTarget, m_RaycastPadding
    take('<B'); align()                                            # m_Maskable
    for _ in range(take('<i')[0]):                                 # m_OnCullStateChanged calls
        take('<iq'); string(); string(); take('<i'); take('<iq'); string(); take('<i'); take('<f'); string()
        take('<B'); align(); take('<i')
    take('<iq'); take('<ii'); take('<B'); align(); take('<iii')    # m_Font, size, style, best fit, min, max, alignment
    take('<B'); align(); take('<B'); align(); take('<ii'); take('<f')   # align by geometry, rich text, wrap, overflow, spacing
    return string()


def ui_texts(env) -> list:
    found = {}
    for o in env.objects:
        if o.type.name != 'MonoBehaviour':
            continue
        try:
            mb = o.read(check_read=False)
            if mb.m_Script.deref().read().m_ClassName != 'Text':
                continue
            go = mb.m_GameObject.deref().read()
            chain = [go.m_Name]   # the GameObject's name, its parent's, ... up to the root
            tr = next((t for t in ((c.component if hasattr(c, 'component') else c[1]).deref()
                                   for c in go.m_Component) if t.type.name in ('Transform', 'RectTransform')), None)
            f = tr.read().m_Father if tr else None
            while f is not None and f.m_PathID:
                ft = f.deref().read()
                chain.append(ft.m_GameObject.deref().read().m_Name)
                f = ft.m_Father
            value = _ui_text_value(o.get_raw_data())
            parent = chain[1] if len(chain) > 1 else None
            found.setdefault((go.m_Name, parent), value)
            found.setdefault((go.m_Name, parent, chain[-1]), value)
        except Exception:
            continue
    lacking = [k for k in UI_TEXTS if k not in found]
    if lacking:
        raise ValueError('UI labels missing: ' + ', '.join(f'{a}/{b}' for b, a in lacking))
    out = [found[k] for k in UI_TEXTS]
    out[0] = re.sub(r'\s*\d+$', '', out[0])
    return out


def _ui(env, congrats) -> bytes:
    """"CUI3", the UI_TEXTS labels, then u32 n and LevelCompletedBlockController's
    n textsCongrats (one shown at random per completed level); assets._Writer strings"""
    w = assets._Writer(b'CUI3')
    for s in ui_texts(env):
        w.str(s)
    w.u32(len(congrats))
    for s in congrats:
        w.str(s)
    return w.finish()


def _sprites(env, masks, log):
    """res.pak items: the atlas sprites minus ads / phone-only / per-mask frames,
    then every mask's frames under mask<i>_<anim><k>"""
    atlas = set()
    for o in env.objects:
        if o.type.name == 'SpriteAtlas':
            atlas |= set(o.read().m_PackedSpriteNamesToIndex)
    ads = sorted(n for n in atlas if is_ad(n))
    want = {n for n in atlas if not is_ad(n) and n not in PHONE_SPRITES and not MASK_FRAME.match(n)}
    art = {f'mask{i}_{a}{k}': n for i, (frames, _) in enumerate(masks)
           for a, _ in economy.MASK_ANIMS for k, n in enumerate(frames[a], 1) if n}
    by_sprite = {}
    for entry, n in art.items():
        by_sprite.setdefault(n, []).append(entry)
    items = []
    for o in env.objects:
        if o.type.name != 'Sprite':
            continue
        name = o.peek_name()
        if name not in want and name not in by_sprite:
            continue
        d = o.read()
        im = d.image.convert('RGBA')
        r, off, piv = d.m_Rect, d.m_RD.textureRectOffset, d.m_Pivot
        x0, y0 = round(off.x - r.width * piv.x), round(r.height * piv.y - off.y - im.height)
        if name in want:
            want.discard(name)
            items.append((name, im, x0, y0, 1))
        for entry in by_sprite.pop(name, ()):
            items.append((entry, im, x0, y0, 1))
    if want or by_sprite:
        raise ValueError('sprites missing: ' + ', '.join(sorted(want | set(by_sprite))[:8]))
    log(f'left out: {len(ads)} ad/purchase sprites ({", ".join(ads)}) and the phone-only screens')
    log(f'XAPK: {len(items)} sprites ({len(art)} mask frames of {len(masks)} masks)')
    return items


def _sounds(fsb: dict, masks, log) -> dict:
    out, clips = {}, []
    for clip in {c for _, c in masks if c}:
        if clip not in fsb:
            raise ValueError(f'mask jump clip missing: {clip}')
    for name in sorted(fsb):
        data = audio.decode_fsb(fsb[name])
        if name in SFX_MUSIC:
            out[SFX_MUSIC[name]] = audio.to_ogg(data)
            continue
        pcm = audio.to_s16(data)
        while len(pcm) >= 2 and pcm[-2:] == b'\0\0':
            pcm = pcm[:-2]
        clips.append((name, pcm))
    lacking = sorted(set(SFX_MUSIC) - set(fsb))
    if lacking:
        raise ValueError('music missing: ' + ', '.join(lacking))
    out['sfx'] = assets._sfx(clips)
    log(f'XAPK: {len(clips)} sounds, {len(SFX_MUSIC)} music clips')
    return out


def build(apk: str, env, fsb: dict, log=print, fan_translations=False) -> dict:
    """apk: the user's Color XAPK; env: its UnityPy environment; fsb: {clip: FSB bank}"""
    levels = next((o.read() for o in env.objects if o.type.name == 'TextAsset' and o.peek_name() == 'levels'), None)
    if levels is None:
        raise ValueError('the package has no `levels` TextAsset')
    raw = levels.m_Script.encode('utf-8', 'surrogateescape') if isinstance(levels.m_Script, str) else bytes(levels.m_Script)
    n = check_levels(raw)
    gc, masks, congrats = _unity(apk)
    lang_codes, str_keys, str_table = _string_table(load_strings(fan_translations))
    out = {'levels': raw, 'palettes': palettes(gc), 'masks': _masks_entry(masks),
           'res.pak': assets._pack_res(_sprites(env, masks, log), log), 'font': _font(env, str_table),
           'ui': _ui(env, congrats),
           # SplashScreen's LogoPG / LogoHM in full colour (src/common/res.c res_images), plus the
           # Color UI strings and language names (src/color/hud.c, src/common/lang.c)
           'tables': assets._tables({}, lang_codes, str_keys, str_table, assets.splash_images(env))}
    out.update(_sounds(fsb, masks, log))
    log(f'levels: {n} ({n * 3} stages); palettes: {len(gc["mainColors"])}; '
        f'languages: {", ".join(lang_codes)}')
    return out


def icon(env, log=print) -> bytes:
    """ICON0 (144 x 80): GameCanvas's gameLogoBlock as the game leaves it, on black:
    the white logo (imgLogo, Logo_reveal_13, 170 x 70 units, bottom 20 under the
    line), the line (imgLine, Line_for_settings sliced, 108 x 1) and "COLOR"
    (lblLogo, size 16, white, top on the line), a canvas unit a pixel"""
    from ..totm import roulette_art
    from PIL import Image
    spr = roulette_art._sprites(env, {'Line_for_settings'})
    full = {o.peek_name(): o.read() for o in env.objects
            if o.type.name == 'Sprite' and o.peek_name() == 'Logo_reveal_13'}
    if 'Logo_reveal_13' not in full or 'Line_for_settings' not in spr:
        raise ValueError('icon sprites missing: Logo_reveal_13 / Line_for_settings')
    from ..totm.font import extract_font
    font = extract_font(env)
    if font is None:
        raise ValueError('the package has no hm_pxl_01-Regular font')
    atlas, glyphs, (ascent, cap, line_h) = font
    by_cp = {g[0]: g for g in glyphs}
    # the logo's full sprite rect (its padding places it: pivot bottom centre at y -20)
    lo = full['Logo_reveal_13']
    r, off, tex = lo.m_Rect, lo.m_RD.textureRectOffset, lo.image.convert('RGBA')
    logo = Image.new('RGBA', (int(r.width), int(r.height)), (0, 0, 0, 0))
    logo.paste(tex, (round(off.x), round(r.height - off.y - tex.height)))
    logo = logo.resize((170, 70), Image.NEAREST)
    # the label: hm_pxl_01 baked at a quarter (16 px glyphs) is a texel a unit at size 16
    word = 'COLOR'
    adv = sum(by_cp[ord(c)][7] for c in word)
    label = Image.new('RGBA', (adv, ascent + 8), (0, 0, 0, 0))
    x = 0
    for c in word:
        cp, gx, gy, gw, gh, ox, oy, a = by_cp[ord(c)]
        if gw and gh:
            label.alpha_composite(atlas.crop((gx, gy, gx + gw, gy + gh)), (x + ox, ascent - oy))
        x += a
    label = label.crop(label.getbbox())
    # 0 = the line; the block spans the logo's top (50 up) to the label's bottom
    canvas = Image.new('RGBA', (144, 80), (0, 0, 0, 255))
    logo = logo.crop(logo.getbbox()) if logo.getbbox() else logo
    # the logo's art ends 20 units up its rect, on the line; the label's 22-unit box hangs
    # under the line with the glyphs centred (3 units clear); 1 pixel kept under the logo
    top = (80 - (logo.height + 1 + 1 + 3 + label.height)) // 2
    canvas.alpha_composite(logo, ((144 - logo.width) // 2, top))
    ln = spr['Line_for_settings'].convert('RGBA')
    edge = min(42, ln.width // 2 - 1)
    mid = ln.crop((edge, 0, ln.width - edge, ln.height)).resize((108 - 2 * edge, ln.height), Image.NEAREST)
    bar = Image.new('RGBA', (108, ln.height), (0, 0, 0, 0))
    bar.paste(ln.crop((0, 0, edge, ln.height)), (0, 0))
    bar.paste(mid, (edge, 0))
    bar.paste(ln.crop((ln.width - edge, 0, ln.width, ln.height)), (108 - edge, 0))
    y = top + logo.height + 1
    canvas.alpha_composite(bar, ((144 - 108) // 2, y))
    canvas.alpha_composite(label, ((144 - label.width) // 2, y + ln.height + 3))
    out = io.BytesIO()
    canvas.convert('RGB').save(out, 'PNG', optimize=True)
    return out.getvalue()


def main(argv) -> int:
    """totm-builder color-data <Color XAPK> <out.DAT> [--fan-translations]: the Color data container (engine work and tests)"""
    args = list(argv[1:])
    fan = '--fan-translations' in args
    args = [a for a in args if a != '--fan-translations']
    if len(args) != 2:
        print(main.__doc__)
        return 2
    apk, out = args
    import UnityPy
    from .. import container
    from ..totm.audio import audio_banks
    from ..totm.unity import extract_unity
    fsb = {}
    for name, _, blob in audio_banks(apk):
        fsb.setdefault(name, blob)
    data = container.pack(build(apk, UnityPy.load(extract_unity(apk)), fsb, fan_translations=fan))
    with open(out, 'wb') as f:
        f.write(data)
    print(f'written: {out} ({len(data) / 1048576:.1f} MiB)')
    return 0
