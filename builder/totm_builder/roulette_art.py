"""The original game's chest wheel (PopupRoulette) art for the PSP game data.

Read from the Android APK (Unity 2020.3, IL2CPP) by builder/totm_builder/assets.py
--apk=. Layout facts come from the PopupRoulette prefab (see
research/roulette.md): canvas units are drawn at one PSP pixel each.

build(env) -> (items, hm_adv), env from lang_art.load(apk):
  items  [(name, RGBA image, left, top, texels_per_unit)], left/top = the
         image's corner from its anchor in units (y down)
  hm_adv advance of each ASCII glyph of the hm_pxl_01 font, font pixels
"""
from PIL import Image

from . import lang_art

# Sprites drawn as they are (1 texel = 1 canvas unit), anchored at their centre
NATIVE = ['Pop_up', 'Pop_up_new_level', 'Button', 'Line_for_settings', 'Chest_big', 'Chest_small',
          'Coin_icon', 'Circle', 'Wheel_prize', 'Arrow', '0_Char_idle_6', 'Middle']

def _sprites(env, want):
    found = {}
    for o in env.objects:
        if o.type.name != 'Sprite':
            continue
        try:
            d = o.read()
        except Exception:
            continue
        if d.m_Name in want and d.m_Name not in found:
            found[d.m_Name] = d.image.convert('RGBA')
    return found


def build(env):
    spr = _sprites(env, set(NATIVE))
    missing = (set(NATIVE)) - set(spr)
    if missing:
        raise SystemExit('APK sprites missing: %s' % ', '.join(sorted(missing)))
    glyphs = lang_art.font_glyphs(env, lang_art.LATIN, set(range(32, 127)), 8)
    items = []
    for name in NATIVE:
        im = spr[name]
        items.append((name, im, -(im.width // 2), -(im.height // 2), 1))
    adv = [0] * 128
    for code, (img, left, top, a) in glyphs.items():
        adv[code] = a
        if img.width > 1 or img.getpixel((0, 0))[3]:
            items.append(('hm_%d' % code, img, left, top, 1))
    return items, adv
