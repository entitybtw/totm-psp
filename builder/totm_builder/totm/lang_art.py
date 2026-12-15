"""The original game's UI strings in every language it ships, and the glyphs
they need, for the PSP game data (builder/totm_builder/assets.py).

Sources in the Android APK (Unity 2020.3):
  Language.<code> TextAssets: ResX XML, <data name="str.key"><value>.
  hm_pxl_01-Regular: the Latin/Cyrillic pixel font, 8 texels a font pixel
  (size 64). hm_pxl_01_ch-Regular (Chinese/Japanese) and hm_pxl_01_kr-Regular
  (Korean): size 32, rasterised at about 1 texel a pixel - not on a pixel
  grid. In Unity a Text of size F draws them at F/32 per texel against F/64
  for the Latin font, i.e. a CJK glyph only ~5 font pixels high; that is not
  readable at the PSP's 1 font pixel a screen pixel, so they are kept at 2
  texels a font pixel (~11 px) and moved down to centre on the caps line.
  Recorded deviation, see research/localization.md.

load(apk) -> UnityPy environment (one load shared with roulette_art)
load_fan() -> {code: {name_key, name, strings}} from fan_translations.json
font_glyphs(env, font, codes, texels, dy) -> {code: (img, left, top, adv)}
build(env, fan=False) -> (items, adv, langs, keys, table)
  items  [(name, RGBA image, left, top, 1)] entries 'hm_<code>' for the
         non-ASCII characters the kept strings use
  adv    {code: advance in font pixels} for those characters
  langs  language codes, 'en' first, in the in-game Settings order; fan
         languages (fan=True) are appended after the APK's, with their
         language name key added to the table
  keys   sorted kept keys
  table  {lang: [string or None per key]}; None: the English one is used
         (missing key, or a character no font has - checked here, at build)
"""
import json
import os
import xml.etree.ElementTree as ET

from PIL import Image

from .unity import extract_unity

LANGS = ['en', 'de', 'es', 'fr', 'it', 'pt', 'ru', 'ja', 'ko', 'zh-CHT']

# keys of features the PSP port does not have (purchases, notifications,
# sharing, subscriptions, the later season/event screens); all others are kept
DROP = ('str.iap', 'str.notification', 'str.share', 'str.subscription', 'str.skipit', 'str.season',
        'str.tombPass', 'str.rate', 'str.notif', 'str.playPass', 'str.whatsNew', 'str.manage',
        'str.btn.terms', 'str.btn.privacy', 'str.termsAndPrivacy', 'str.credits.', 'str.event',
        'str.btn.oneMonth', 'str.btn.oneWeek', 'str.btn.oneYear', 'str.btn.subscribe', 'str.btn.tryFo')

# keys the engine asks for -> the key an older APK uses in the same place
# (1.2.28: the wheel's BtnClaim label is str.mission.claim, a wheel-only mask's
# shop cell says str.btn.gainFromRoulette); used only where the APK lacks the key
KEY_ALIASES = {'str.btn.claim': 'str.mission.claim', 'str.winNewMask': 'str.btn.gainFromRoulette'}

# the port's own texts (port.* keys), translated by hand, merged with the APK's
import totm_builder  # noqa: E402  (its folder holds the data files, also when frozen)
PORT_STRINGS = os.path.join(os.path.dirname(os.path.abspath(totm_builder.__file__)), 'port_strings.json')
# the project's own fan translations (GPL-3.0 strings), merged only when asked
FAN_STRINGS = os.path.join(os.path.dirname(os.path.abspath(totm_builder.__file__)), 'fan_translations.json')

LATIN = 'hm_pxl_01-Regular'
CJK_TEXELS = 2      # texels a font pixel for the CJK fonts (see above)

# Ukrainian letters the APK's Latin/Cyrillic font lacks (it has Russian Cyrillic
# only), drawn on the same 5 px grid as the font's own glyphs: (rows, advance)
UK_GLYPHS = {
    0x406: (["###", ".#.", ".#.", ".#.", "###"], 4),            # І
    0x407: (["#.#", "...", "###", ".#.", ".#.", ".#.", "###"], 4),  # Ї
    0x456: (["#", "#", "#", "#", "#"], 2),                      # і
    0x457: (["#.#", "...", ".#.", ".#.", ".#.", ".#.", ".#."], 4),  # ї
    0x404: ([".###", "#...", "####", "#...", ".###"], 5),       # Є
    0x454: (["###", "#..", "###", "#..", "###"], 4),            # є
    0x490: (["..#", "###", "#..", "#..", "#..", "#.."], 4),     # Ґ
    0x491: (["..#", "###", "#..", "#..", "#..", "#.."], 4),     # ґ
}


def load_fan():
    """{code: {name_key, name, strings}} from fan_translations.json"""
    with open(FAN_STRINGS, encoding='utf-8') as f:
        data = json.load(f)
    out = {}
    for code, entry in data.get('languages', {}).items():
        if code in LANGS:
            raise SystemExit('%s: %s is already an APK language' % (FAN_STRINGS, code))
        if not isinstance(entry, dict) or not entry.get('name_key') or not entry.get('name') \
                or not isinstance(entry.get('strings'), dict):
            raise SystemExit('%s: bad language entry %r' % (FAN_STRINGS, code))
        if not all(isinstance(k, str) and k and isinstance(v, str) for k, v in entry['strings'].items()):
            raise SystemExit('%s: bad string in %s' % (FAN_STRINGS, code))
        out[code] = entry
    return out


def load(apk):
    import UnityPy
    return UnityPy.load(extract_unity(apk))


def load_languages(env):
    langs = {}
    for o in env.objects:
        if o.type.name != 'TextAsset':
            continue
        d = o.read()
        if not d.m_Name.startswith('Language.'):
            continue
        s = d.m_Script
        b = s.encode('utf-8', 'surrogateescape') if isinstance(s, str) else bytes(s)
        root = ET.fromstring(b.decode('utf-8-sig'))
        langs[d.m_Name[9:]] = {e.get('name'): (e.findtext('value') or '') for e in root.iter('data')}
    missing = set(LANGS) - set(langs)
    if missing:
        raise SystemExit('APK languages missing: %s' % ', '.join(sorted(missing)))
    for want, have in KEY_ALIASES.items():
        for row in langs.values():
            if want not in row and have in row:
                row[want] = row[have]
    with open(PORT_STRINGS, encoding='utf-8') as f:
        port = json.load(f)
    for key, row in port.items():
        if key.startswith('_'):
            continue
        if not key.startswith('port.') or 'en' not in row:
            raise SystemExit('%s: %s needs the port. prefix and an en string' % (PORT_STRINGS, key))
        for lang, text in row.items():
            langs[lang][key] = text
    return langs


def _font(env, name):
    for o in env.objects:
        if o.type.name != 'Font':
            continue
        t = o.read_typetree()
        if t['m_Name'] != name:
            continue
        for o2 in env.objects:
            if o2.type.name == 'Texture2D' and o2.path_id == t['m_Texture']['m_PathID'] and \
                    o2.assets_file == o.assets_file:
                return t, o2.read().image.convert('RGBA')
    raise SystemExit('%s not found in the APK' % name)


def font_codes(env, name):
    return {r['index'] for r in _font(env, name)[0]['m_CharacterRects']}


def font_glyphs(env, name, codes, texels, dy=0):
    """Glyphs of the font's characters in codes at texels a font pixel. Rows
    are stored upside down, glyphs keep 1 texel of padding; left/top: the
    image's corner from the pen on the baseline (y down) plus dy, adv: the
    advance, all in font pixels. The space gets a 1 x 1 empty image."""
    t, tex = _font(env, name)
    W, H = tex.size
    glyphs = {}
    for r in t['m_CharacterRects']:
        c = r['index']
        if c not in codes:
            continue
        u, v = r['uv'], r['vert']
        x0 = round(u['x'] * W)
        y0 = round((1 - u['y']) * H)
        w = round(u['width'] * W)
        h = round(-u['height'] * H)
        g = tex.crop((x0, y0, x0 + w, y0 + h)) if w > 0 and h > 0 else Image.new('RGBA', (1, 1))
        # stored upside down; "flipped" glyphs are turned a quarter clockwise
        g = g.transpose(Image.ROTATE_90 if r['flipped'] else Image.FLIP_TOP_BOTTOM)
        box = g.getchannel('A').point(lambda q: 255 if q >= 128 else 0).getbbox()
        adv = round(r['advance'] / texels)
        if not box:
            glyphs[c] = (Image.new('RGBA', (1, 1), (0, 0, 0, 0)), 0, 0, adv)
            continue
        gw, gh = round((box[2] - box[0]) / texels), round((box[3] - box[1]) / texels)
        # average each font pixel's block (a few icon glyphs are not on an exact grid)
        alpha = g.getchannel('A').crop(box).resize((max(1, gw), max(1, gh)), Image.BOX)
        img = Image.new('RGBA', alpha.size, (255, 255, 255, 255))
        img.putalpha(alpha.point(lambda q: 255 if q >= 110 else 0))
        # the quad's top-left is (vert.x, vert.y) above the baseline, y up
        glyphs[c] = (img, round((v['x'] + box[0]) / texels), -round((v['y'] - box[1]) / texels) + dy, adv)
    return glyphs


def _uk_glyphs():
    out = {}
    for code, (rows, adv) in UK_GLYPHS.items():
        img = Image.new('RGBA', (max(len(r) for r in rows), len(rows)), (0, 0, 0, 0))
        px = img.load()
        for y, row in enumerate(rows):
            for x, ch in enumerate(row):
                if ch == '#':
                    px[x, y] = (255, 255, 255, 255)
        out[code] = (img, 0, -len(rows), adv)
    return out


def build(env, fan=False):
    src = load_languages(env)
    fan_langs = load_fan() if fan else {}
    langs = list(LANGS) + [c for c in sorted(fan_langs) if c not in LANGS]
    for code in fan_langs:
        src[code] = {}
    for code, entry in fan_langs.items():
        name_key = entry['name_key']
        if name_key in src['en']:
            raise SystemExit('%s: %s already exists' % (FAN_STRINGS, name_key))
        src['en'][name_key] = entry['name']
        src[code][name_key] = entry['name']
        for k, v in entry['strings'].items():
            if k in src['en'] and not k.startswith(DROP):
                src[code][k] = v
    keys = sorted(k for k in src['en'] if not k.startswith(DROP))
    latin = font_codes(env, LATIN)
    ch = font_codes(env, 'hm_pxl_01_ch-Regular')
    kr = font_codes(env, 'hm_pxl_01_kr-Regular')
    # which font draws each character: the Latin one where it has it, Hangul
    # from the Korean font, the rest from the Chinese/Japanese one
    want = {LATIN: set(), 'hm_pxl_01_ch-Regular': set(), 'hm_pxl_01_kr-Regular': set()}
    synth = set(UK_GLYPHS) if fan_langs else set()

    def font_of(c):
        if c < 128 or c in latin or c in synth:
            return LATIN
        if 0xac00 <= c <= 0xd7a3 or 0x3130 <= c <= 0x318f:
            return 'hm_pxl_01_kr-Regular' if c in kr else None
        return 'hm_pxl_01_ch-Regular' if c in ch else 'hm_pxl_01_kr-Regular' if c in kr else None

    table = {}
    for lang in langs:
        row = []
        for k in keys:
            s = src[lang].get(k)
            if s is not None and lang != 'en' and (s == '' or any(font_of(ord(c)) is None for c in s if c != '\n')):
                if (k.startswith('port.') or lang in fan_langs) and s:
                    print('lang_art: %s %s needs glyphs the fonts lack (%s), English used' %
                          (lang, k, ''.join(sorted({c for c in s if c != '\n' and font_of(ord(c)) is None}))))
                s = None                   # an empty plural slot or a missing glyph: English
            if s is not None:
                for c in s:
                    f = font_of(ord(c))
                    if ord(c) > 127 and f:
                        want[f].add(ord(c))
            row.append(s)
        table[lang] = row
    glyphs = font_glyphs(env, LATIN, want[LATIN], 8)
    if fan_langs:
        for code, g in _uk_glyphs().items():
            if code in want[LATIN]:
                glyphs[code] = g
    # CJK: em box 32 up / 12 down at size 32, its middle ~10 texels (5 px)
    # above the baseline; the Latin caps' middle is 2.5 px: 3 px down
    glyphs.update(font_glyphs(env, 'hm_pxl_01_ch-Regular', want['hm_pxl_01_ch-Regular'], CJK_TEXELS, 3))
    glyphs.update(font_glyphs(env, 'hm_pxl_01_kr-Regular', want['hm_pxl_01_kr-Regular'], CJK_TEXELS, 3))
    items, adv = [], {}
    for code, (img, left, top, a) in sorted(glyphs.items()):
        adv[code] = a
        if img.width > 1 or img.getpixel((0, 0))[3]:
            items.append(('hm_%d' % code, img, left, top, 1))
    return items, adv, langs, keys, table
