"""Builder unit tests: the formats the engine reads, without game files."""
import io
import os
import shutil
import struct
import sys
import tempfile
import threading
import unittest
import zipfile

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..', 'builder'))
from totm_builder import assets  # noqa: E402
from totm_builder import audio  # noqa: E402
from totm_builder.color import extract as color  # noqa: E402
from totm_builder.totm import extract as totm_extract  # noqa: E402
from totm_builder import container  # noqa: E402
from totm_builder import detect  # noqa: E402
from totm_builder.totm import economy  # noqa: E402
from totm_builder.totm import font as font_mod  # noqa: E402
from totm_builder.totm import lang_art  # noqa: E402
from totm_builder import features  # noqa: E402
from totm_builder import gui  # noqa: E402
from totm_builder import pbp  # noqa: E402

ECONOMY_JSON = os.path.join(os.path.dirname(__file__), '..', 'data', 'economy', 'com.playgendary.tom-1.15.1.json')


class Formats(unittest.TestCase):
    def test_container_roundtrip_and_alignment(self):
        entries = {'b': b'x' * 100, 'a': b'', 'game.pak': bytes(range(256)) * 3}
        blob = container.pack(entries)
        self.assertEqual(container.unpack(blob), entries)
        n = struct.unpack_from('<I', blob, 8)[0]
        for i in range(n):
            _, off, size = struct.unpack_from('<24sII', blob, 12 + 32 * i)
            self.assertEqual(off % 64, 0)
            self.assertLessEqual(off + size, len(blob))

    def test_container_rejects_long_names(self):
        with self.assertRaises(ValueError):
            container.pack({'x' * 24: b''})

    def test_pbp_roundtrip(self):
        parts = {name: bytes([i]) * (i * 3) for i, name in enumerate(pbp.PBP_PARTS)}
        self.assertEqual(pbp.read_pbp(pbp.write_pbp(parts)), parts)
        with self.assertRaises(ValueError):
            pbp.read_pbp(b'nope' * 20)

    def test_sfo(self):
        sfo = pbp.read_sfo(pbp.make_sfo('Tomb Of The Mask'))
        self.assertEqual(sfo['TITLE'], 'Tomb Of The Mask')
        self.assertEqual(sfo['CATEGORY'], 'MG')
        self.assertEqual(sfo['BOOTABLE'], 1)
        self.assertEqual(pbp.read_sfo(pbp.make_sfo('Томб マスク'))['TITLE'], 'Томб マスク')
        with self.assertRaises(ValueError):
            pbp.make_sfo('x' * 200)

    def test_tables_writer_layout(self):
        w = assets._Writer(b'TBL2')
        w.str('ab')
        w.str(None)
        w.blob(b'\1\2\3\4')
        out = w.finish()
        self.assertEqual(out[:4], b'TBL2')
        self.assertEqual(struct.unpack_from('<I', out, 4)[0], 2)
        self.assertEqual(out[8:12], b'ab\0\0')
        self.assertEqual(struct.unpack_from('<I', out, 12)[0], 0xffffffff)
        off = struct.unpack_from('<I', out, 16)[0]
        self.assertEqual(off % 16, 0)
        self.assertEqual(out[off:off + 4], b'\1\2\3\4')



class Audio(unittest.TestCase):
    def test_long_ogg_on_a_small_thread_stack(self):
        """the GUI encodes on a QThread (8 MiB stack): a ~2 min track in one
        libvorbis write overflowed it and killed the process (SIGSEGV)"""
        import numpy as np
        import soundfile
        data = (np.sin(np.arange(2_500_000) * 0.05) * 0.5).astype(np.float32)
        out = []
        old = threading.stack_size(8 << 20)
        try:
            t = threading.Thread(target=lambda: out.append(audio.to_ogg(data)))
            t.start()
            t.join()
        finally:
            threading.stack_size(old)
        back, rate = soundfile.read(io.BytesIO(out[0]), dtype='float32')
        self.assertEqual((len(back), rate), (len(data), audio.RATE))

    def test_trim_silence(self):
        self.assertEqual(audio.trim_silence(b'\x01\x00\x02\x00\0\0\0\0'), b'\x01\x00\x02\x00')
        self.assertEqual(audio.trim_silence(b'\0\0'), b'')
        self.assertEqual(audio.trim_silence(b''), b'')
        self.assertEqual(audio.trim_silence(b'\x01\x00'), b'\x01\x00')

    def test_ogg_is_deterministic(self):
        """libsndfile chooses a random Ogg stream serial; the packed bytes must
        not change between builds of the same input"""
        import numpy as np
        import soundfile
        data = (np.sin(np.arange(40000) * 0.05) * 0.5).astype(np.float32)
        one, two = audio.to_ogg(data), audio.to_ogg(data)
        self.assertEqual(one, two)
        p = 0
        while p < len(one):
            self.assertEqual(one[p:p + 4], b'OggS')
            nseg = one[p + 26]
            end = p + 27 + nseg + sum(one[p + 27:p + 27 + nseg])
            self.assertEqual(struct.unpack_from('<I', one, p + 14)[0], 0x544f4d31)
            page = bytearray(one[p:end])
            got = struct.unpack_from('<I', page, 22)[0]
            page[22:26] = b'\0\0\0\0'
            self.assertEqual(got, audio._ogg_crc(bytes(page)))
            p = end
        self.assertEqual(p, len(one))
        back, rate = soundfile.read(io.BytesIO(one), dtype='float32')
        self.assertEqual((len(back), rate), (len(data), audio.RATE))


class OpenFiles(unittest.TestCase):
    @unittest.skipUnless(sys.platform != 'win32', 'POSIX limits')
    def test_open_file_limit_raised(self):
        """UnityPy keeps ~1700 loose Data files of 1.2.28 open; a desktop
        session's soft limit of 1024 made the build fail"""
        import resource
        from totm_builder import build
        old = resource.getrlimit(resource.RLIMIT_NOFILE)
        if old[1] != resource.RLIM_INFINITY and old[1] <= 2048:
            self.skipTest('hard limit too low to tell')
        try:
            resource.setrlimit(resource.RLIMIT_NOFILE, (1024, old[1]))
            build.raise_open_file_limit()
            self.assertGreater(resource.getrlimit(resource.RLIMIT_NOFILE)[0], 2048)
        finally:
            resource.setrlimit(resource.RLIMIT_NOFILE, old)


class Detection(unittest.TestCase):
    def test_only_android_packages(self):
        """the builder's only input is the APK: other zips are not game files"""
        path = os.path.join(os.environ.get('TMPDIR', '/tmp'), 'totm_builder_test.sb3')
        with zipfile.ZipFile(path, 'w') as z:
            z.writestr('project.json', '{"targets": []}')
        try:
            self.assertIsNone(detect.identify(path))
        finally:
            os.remove(path)


class Color(unittest.TestCase):
    def test_levels_record_walk(self):
        stage = lambda w, h: bytes([0, w, h]) + bytes(w * h)
        self.assertEqual(color.check_levels(stage(2, 3) * 3 + stage(8, 8) * 3), 2)
        for bad in (stage(2, 2) * 2, stage(2, 2) * 3 + b'\0', bytes([0, 0, 4]) * 3, b''):
            with self.assertRaises(ValueError):
                color.check_levels(bad)

    def test_palettes_entry(self):
        gc = {'mainColors': [[1, 0, 0, 1], [0, .5, 1, 1]], 'subColors': [[0, 0, 1, 1], [1, 1, 1, 0]],
              '_yellowColor': [1, .965, 0, 1], '_greenColor': [0, 1, .824, 1], '_freezeColor': [.729] * 3 + [1]}
        b = color.palettes(gc)
        self.assertEqual(b[:4], b'CPAL')
        self.assertEqual(struct.unpack_from('<I4I3I', b, 4),
                         (2, 0xff0000ff, 0xffff0000, 0xffff8000, 0x00ffffff, 0xff00f6ff, 0xffd2ff00, 0xffbababa))

    def test_ad_art_never_packed(self):
        """ads, purchases and the subscription are cut, not ported (docs/COLOR.md)"""
        for n in ('Video_small', 'No_ads', 'Icon_remove_ads', 'Shop_button', 'sbscr_gem', 'sub_ill_1_01',
                  'btn_banner_close_bg_0'):
            self.assertTrue(color.is_ad(n), n)
        for n in ('Brush', 'Dot_game', 'Revive_1', 'icon_coin', 'Settings_button'):
            self.assertFalse(color.is_ad(n), n)

    def test_detect_tells_the_games_apart(self):
        found = [detect.Found('a', 'apk', True, '', (1, 15, 1)), detect.Found('b', 'apk', True, '', (1, 10, 57), 'color')]
        self.assertEqual(detect.best(found, 'apk').path, 'a')
        self.assertEqual(detect.best(found, 'apk', 'color').path, 'b')
        self.assertEqual(detect.SUPPORTED[detect.COLOR][0], 'color')

    def test_build_picks_the_game_and_its_defaults(self):
        from totm_builder import build
        from unittest import mock
        apk = os.path.join(self.tmp(), 'game.apk')
        with zipfile.ZipFile(apk, 'w') as z:
            z.writestr('x', b'')
        for game, other in (('totm', 'color'), ('color', 'totm')):
            hit = detect.Found(apk, 'apk', True, 'that game', (1, 0, 0), game)
            with mock.patch.object(detect, 'identify', return_value=hit):
                opts = build.Options(apk=apk, out='.')
                self.assertIs(build.check_inputs(opts), build.GAMES[game])   # the package decides
                self.assertEqual((opts.game, opts.title, opts.folder),
                                 (game, build.GAMES[game].title, build.GAMES[game].folder))
                with self.assertRaisesRegex(build.BuildError, 'not ' + detect.GAMES[other]):
                    build.check_inputs(build.Options(apk=apk, out='.', game=other))
        self.assertEqual(set(build.GAMES), set(detect.GAMES))
        self.assertNotEqual(build.GAMES['totm'].disc_id, build.GAMES['color'].disc_id)

    def tmp(self):
        d = tempfile.mkdtemp()
        self.addCleanup(shutil.rmtree, d, True)
        return d


class ResPak(unittest.TestCase):
    def test_layout_matches_src_res_c(self):
        from PIL import Image
        red = Image.new('RGBA', (3, 2), (255, 255, 255, 255))
        blob = assets._pack_res([('a', red, -1, -2, 1), ('b', red, 0, 0, 2)], log=lambda *_: None)
        self.assertEqual(blob[:8], b'RESPAK3\0')
        n, pages = struct.unpack_from('<II', blob, 8)
        self.assertEqual((n, pages), (2, 1))
        name, _, page, flags, res, x, y, w, h, left, top = struct.unpack_from('<40sBBBBHHHHhh', blob, 16)
        self.assertEqual((name.rstrip(b'\0'), page, flags, res, w, h, left, top), (b'a', 0, 1, 1, 3, 2, -1, -2))
        # both sprites share one copy of the identical pixels
        self.assertEqual(struct.unpack_from('<HH', blob, 16 + 56 + 44), (x, y))
        off = (16 + 2 * 56 + 63) & ~63
        self.assertEqual(len(blob), off + 64 + assets.PAGE * assets.PAGE // 2)

    def test_art_colour_gets_its_own_clut_entry(self):
        """the spider mask's red (255, 12, 0) is not in PAL: with art_colours it
        gets a CLUT entry instead of the nearest purple; exact REMAP red stays
        white and near-white stays white"""
        from PIL import Image
        im = Image.new('RGBA', (8, 8), (255, 12, 0, 255))
        im.paste((255, 0, 0, 255), (0, 0, 8, 2))
        im.paste((250, 250, 250, 255), (0, 2, 8, 4))
        quiet = lambda *_: None  # noqa: E731
        pal = assets._art_palette([im], quiet)
        self.assertEqual(pal, assets.PAL + [(255, 12, 0, 255)])
        idx = assets._index_image(im, pal)
        self.assertEqual((idx[0], idx[16], idx[63]), (1, 1, len(assets.PAL)))
        blob = assets._pack_res([('a', im, 0, 0, 1)], quiet, art_colours=True)
        off = (16 + 56 + 63) & ~63
        self.assertEqual(blob[off + 4 * len(assets.PAL):off + 4 * len(assets.PAL) + 4], bytes((255, 12, 0, 255)))
        # without art_colours (the Color builder) the palette is PAL
        blob = assets._pack_res([('a', im, 0, 0, 1)], quiet)
        self.assertEqual(blob[off + 4 * len(assets.PAL):off + 4 * len(assets.PAL) + 4], bytes(4))

    def test_pack_order_is_deterministic(self):
        """sprite discovery order must not move pages: same-stem names of the
        same size previously kept the (set-ordered) input order"""
        from PIL import Image
        quiet = lambda *_: None  # noqa: E731
        a = Image.new('RGBA', (6, 6), (255, 255, 255, 255))
        b = Image.new('RGBA', (6, 6), (0, 0, 0, 255))
        items = [('Bat_1', a, -3, -3, 1), ('Bat_2', b, -3, -3, 1), ('Bat_3', a, -3, -3, 1)]
        one = assets._pack_res(items, quiet)
        two = assets._pack_res(list(reversed(items)), quiet)
        self.assertEqual(one, two)
        self.assertEqual(list(assets._with_aliases({'b': 1, 'a': 2}, {'b', 'a'}, {})), ['a', 'b'])





class FanTranslation(unittest.TestCase):
    def test_file_is_well_formed(self):
        fan = lang_art.load_fan()
        self.assertIn('uk', fan)
        uk = fan['uk']
        self.assertEqual(uk['name_key'], 'str.language.ukrainian')
        self.assertTrue(uk['name'])
        strings = uk['strings']
        self.assertTrue(strings)
        self.assertTrue(all(isinstance(v, str) and v for v in strings.values()))
        for key in ('port.pressXToPlay', 'str.play', 'str.settings', 'str.mission.description.0'):
            self.assertIn(key, strings)

    def test_uk_glyphs(self):
        glyphs = lang_art._uk_glyphs()
        self.assertEqual(set(glyphs), set(lang_art.UK_GLYPHS))
        for img, left, top, adv in glyphs.values():
            self.assertGreater(img.width, 0)
            self.assertGreater(img.height, 0)
            self.assertEqual(top, -img.height)
            self.assertGreater(adv, 0)
            self.assertEqual(img.getchannel('A').getextrema()[1], 255)


class PortStrings(unittest.TestCase):
    def test_scale_labels(self):
        import json
        from totm_builder import data_path
        with open(data_path('port_strings.json'), encoding='utf-8') as f:
            data = json.load(f)
        for key in ('port.mapSize', 'port.popupSize'):
            row = data[key]
            self.assertEqual(set(row), set(lang_art.LANGS))
            for code, value in row.items():
                self.assertIn('{0}', value, (key, code))

    def test_data_path(self):
        from totm_builder import data_path
        self.assertTrue(os.path.isfile(data_path('port_strings.json')))


class ColorStrings(unittest.TestCase):
    def test_file_is_complete(self):
        default = color.load_strings()
        self.assertEqual(list(default), ['en'])
        fan = color.load_strings(fan=True)
        self.assertEqual(list(fan), color.LANGS + ['uk'])
        keys = set(default['en']['strings'])
        self.assertEqual(len(keys), 39)
        self.assertEqual(default['en']['strings']['color.label.map'], 'MAP {0}')
        self.assertEqual(default['en']['strings']['color.scale.auto'], 'AUTO')
        self.assertEqual(default['en']['strings']['color.label.popup'], 'POPUP {0}')
        names = set()
        for code, entry in fan.items():
            self.assertEqual(set(entry['strings']), keys, code)
            self.assertTrue(all(isinstance(v, str) and v for v in entry['strings'].values()), code)
            self.assertTrue(entry['name'], code)
            self.assertNotIn(entry['name_key'], names, code)
            names.add(entry['name_key'])

    def test_string_table_layout(self):
        strings = color.load_strings(fan=True)
        codes, keys, table = color._string_table(strings)
        self.assertEqual(codes, color.LANGS + ['uk'])
        self.assertEqual(keys, sorted(keys))
        self.assertEqual(len(keys), 39 + len(codes))
        names = {e['name_key']: e['name'] for e in strings.values()}
        self.assertTrue(set(names) <= set(keys))
        for code in codes:
            row = table[code]
            self.assertEqual(len(row), len(keys))
            self.assertTrue(all(isinstance(v, str) and v for v in row), code)
            by_key = dict(zip(keys, row))
            for nk, nv in names.items():
                self.assertEqual(by_key[nk], nv)
            for k, v in strings[code]['strings'].items():
                self.assertEqual(by_key[k], v)
        codes, keys, table = color._string_table(color.load_strings(fan=True))
        self.assertEqual(codes[-1], 'uk')
        self.assertIn('str.language.ukrainian', keys)
        self.assertTrue(all(v for v in table['uk']))


class GuiLabels(unittest.TestCase):
    def test_fan_translation_check_box_per_tab(self):
        self.assertEqual(gui.FAN_LABELS['totm'], 'Include fan translations (Ukrainian)')
        self.assertEqual(len(gui.COLOR_FAN_LANGS), len(color.LANGS))
        self.assertEqual(gui.COLOR_FAN_LANGS[-1], 'Ukrainian')
        self.assertEqual(gui.FAN_LABELS['color'],
                         'Include fan translations (' + ', '.join(gui.COLOR_FAN_LANGS) + ')')
        for name in ('German', 'Spanish', 'French', 'Italian', 'Portuguese', 'Russian',
                     'Japanese', 'Korean', 'Chinese', 'Ukrainian'):
            self.assertIn(name, gui.FAN_LABELS['color'])


class ColorFont(unittest.TestCase):
    def test_add_glyphs_packs_and_converts(self):
        from PIL import Image
        atlas = Image.new('RGBA', (16, 16), (0, 0, 0, 0))
        base = [(ord('A'), 0, 0, 4, 6, 0, 5, 5)]
        img = Image.new('RGBA', (4, 5), (255, 255, 255, 255))
        blank = Image.new('RGBA', (1, 1), (0, 0, 0, 0))
        out = font_mod.add_glyphs(atlas, base, {0x3042: (img, 1, -7, 8), 0x20: (blank, 0, 0, 3)})
        self.assertEqual([g[0] for g in out], [0x20, ord('A'), 0x3042])
        self.assertEqual(out[0], (0x20, 0, 0, 0, 0, 0, 0, 3))
        self.assertEqual(out[2], (0x3042, 0, 7, 4, 5, 1, 7, 8))
        self.assertEqual(atlas.getpixel((0, 7)), (255, 255, 255, 255))

    def test_add_glyphs_rejects_duplicates_and_overflow(self):
        from PIL import Image
        img = Image.new('RGBA', (4, 4), (255, 255, 255, 255))
        base = [(ord('A'), 0, 0, 4, 4, 0, 5, 5)]
        with self.assertRaisesRegex(ValueError, 'already packed'):
            font_mod.add_glyphs(Image.new('RGBA', (16, 16)), base, {ord('A'): (img, 0, -4, 4)})
        with self.assertRaisesRegex(ValueError, 'full'):
            font_mod.add_glyphs(Image.new('RGBA', (4, 4)), base, {0x3042: (img, 0, -4, 4)})
        with self.assertRaisesRegex(ValueError, 'out of range'):
            font_mod.add_glyphs(Image.new('RGBA', (16, 16)), [], {0x3042: (img, 0, -300, 4)})

    def test_extract_font_rotates_flipped_glyphs(self):
        from PIL import Image
        from types import SimpleNamespace
        rows = ['###', '#..', '##.', '#..', '#..']
        upright = Image.new('L', (3, 5), 0)
        for y, row in enumerate(rows):
            for x, ch in enumerate(row):
                if ch == '#':
                    upright.putpixel((x, y), 255)
        stored = upright.transpose(Image.Transpose.ROTATE_270)
        tex = Image.new('RGBA', (16, 16), (255, 255, 255, 0))
        mask = Image.new('L', (7, 5), 0)
        mask.paste(stored, (1, 1))
        glyph = Image.new('RGBA', (7, 5), (255, 255, 255, 255))
        glyph.putalpha(mask)
        tex.paste(glyph, (0, 0))
        rect = SimpleNamespace(
            index=ord('F'), advance=4.0, width=4.0, flipped=True,
            uv=SimpleNamespace(x=0.0, y=1.0, width=7 / 16, height=-5 / 16),
            vert=SimpleNamespace(x=-1.0, y=6.0))
        font = SimpleNamespace(
            m_Name='hm_pxl_01-Regular', m_Ascent=8.0, m_LineSpacing=11.0,
            m_Texture=SimpleNamespace(read=lambda: SimpleNamespace(image=tex)),
            m_CharacterRects=[rect])
        env = SimpleNamespace(objects=[SimpleNamespace(
            type=SimpleNamespace(name='Font'), read=lambda: font)])
        atlas, glyphs, (ascent, cap, line) = font_mod.extract_font(env, scale=1)
        self.assertEqual((ascent, cap, line), (8, 5, 11))
        g = glyphs[0]
        self.assertEqual(g[0], ord('F'))
        self.assertEqual(g[3:8], (3, 5, 0, 5, 4))
        im = atlas.crop((g[1], g[2], g[1] + g[3], g[2] + g[4])).getchannel('A')
        got = [''.join('#' if im.getpixel((x, y)) >= 128 else '.' for x in range(im.width))
               for y in range(im.height)]
        self.assertEqual(got, rows)


class Features(unittest.TestCase):
    """Optional features: detected from the APK's data and art; an off one is
    left out of the art and packed neutral."""

    def setUp(self):
        import json
        with open(ECONOMY_JSON) as f:
            self.econ = json.load(f)
        self.sprites = set().union(*(f.sprites | f.title_sprites for f in features.FEATURES.values()))

    def test_detect(self):
        log = []
        self.assertEqual(features.detect(self.econ, self.sprites, log.append), features.all_on())
        no_missions = dict(self.econ, missions=[])
        on = features.detect(no_missions, self.sprites, log.append)
        self.assertFalse(on['missions'])
        self.assertTrue(on['levels'])
        on = features.detect(self.econ, self.sprites - {'Exp_bar'}, log.append)
        self.assertFalse(on['levels'])          # data but no art: off too
        self.assertFalse(features.detect(self.econ, self.sprites - {'wall_switch_0'}, log.append)['wall_switches'])

    def test_left_out(self):
        on = dict(features.all_on(), missions=False)
        skip, tskip = features.left_out(on)
        self.assertIn('Missions_icon', skip)
        self.assertNotIn('Exp_bar', skip)
        self.assertEqual(tskip, set())

    def test_pack_bits_and_neutral_tables(self):
        full = economy.pack(self.econ, log=lambda *_: None)
        self.assertEqual(full[:8], economy.MAGIC)
        self.assertEqual(struct.unpack_from('<I', full, 8)[0], 7)
        # without missions and levels: same size (same layout), bits cleared,
        # and the data no longer required
        bare = dict(self.econ, missions=[], constants={k: v for k, v in self.econ['constants'].items()
                                                         if k != 'level_xp'})
        off = economy.pack(bare, log=lambda *_: None)
        self.assertEqual(len(off), len(full))
        self.assertEqual(struct.unpack_from('<I', off, 8)[0], features.FEATURES['wall_switches'].bit)


if __name__ == '__main__':
    unittest.main()
