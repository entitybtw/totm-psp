"""The build: the user's game files + the engine EBOOT -> a complete EBOOT.PBP."""
from __future__ import annotations

import contextlib
import dataclasses
import io
import os
import shutil
import sys
import tempfile
import zipfile
from importlib import resources

from PIL import Image

from . import container
from . import detect
from . import pbp


@dataclasses.dataclass(frozen=True)
class Game:
    title: str       # default XMB title
    folder: str      # default PSP/GAME/<folder>
    engine: str      # the bundled engine EBOOT, under resources/
    data_file: str   # the data container's name next to the ELF (emulator tests)
    disc_id: str


# the two engines (docs/COLOR.md): each game has its own EBOOT, folder and data;
# the keys and the names shown are detect.GAMES
GAMES = {
    'totm': Game('Tomb Of The Mask', 'TombOfTheMask', 'engine/EBOOT.PBP', 'TOTM.DAT', 'TOTM00001'),
    'color': Game('Tomb Of The Mask: Color', 'TombOfTheMaskColor', 'engine-color/EBOOT.PBP', 'COLOR.DAT',
                  'TOTM00002'),
}
ICON_SIZE = (144, 80)
PIC_SIZE = (480, 272)


@dataclasses.dataclass
class Options:
    apk: str                          # Tomb of the Mask (or Color) for Android (.apk / .xapk)
    out: str                          # output directory
    title: str | None = None          # the XMB title, None = the game's default
    folder: str | None = None         # PSP/GAME/<folder>, None = the game's default
    icon: str | None = None           # ICON0: an image, None = the logo art (auto_art) or none
    background: str | None = None     # PIC1: an image, None = the logo art (auto_art) or none
    auto_art: bool = True             # ICON0 / PIC1 not given: made from the game's logo (logo_art)
    engine: str | None = None         # the engine EBOOT.PBP, None = the bundled one
    data_file: bool = False           # also write TOTM.DAT / COLOR.DAT (for emulator tests)
    game: str | None = None           # 'totm' / 'color' (GAMES), None = the package's game
    fan_translations: bool = False    # include the fan translations (TotM: uk; Color: every language + uk)


class BuildError(Exception):
    pass


def _resource(name: str) -> bytes:
    return resources.files('totm_builder').joinpath('resources', name).read_bytes()


def engine_eboot(path: str | None, game: str = 'totm') -> bytes:
    if path:
        with open(path, 'rb') as f:
            return f.read()
    try:
        return _resource(GAMES[game].engine)
    except (FileNotFoundError, OSError):
        raise BuildError(f'the {detect.GAMES[game]} engine EBOOT.PBP is not bundled with this builder: '
                         'pass it with --engine (from the release page)') from None


def _image(path: str, size, what: str) -> bytes:
    try:
        im = Image.open(path).convert('RGBA')
    except OSError as e:
        raise BuildError(f'{what}: cannot read {path}: {e}') from None
    if im.size != size:
        k = min(size[0] / im.width, size[1] / im.height)
        im = im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))),
                       Image.NEAREST if k >= 1 and k == int(k) else Image.LANCZOS)
        canvas = Image.new('RGBA', size, (0, 0, 0, 0))
        canvas.paste(im, ((size[0] - im.width) // 2, (size[1] - im.height) // 2))
        im = canvas
    out = io.BytesIO()
    im.save(out, 'PNG', optimize=True)
    return out.getvalue()


def _backdrop(icon: bytes) -> bytes:
    """PIC1 (480 x 272): the ICON0 art (the logo on black) twice its size, centred on black"""
    im = Image.open(io.BytesIO(icon)).convert('RGBA')
    im = im.resize((im.width * 2, im.height * 2), Image.NEAREST)
    canvas = Image.new('RGBA', PIC_SIZE, (0, 0, 0, 255))
    canvas.alpha_composite(im, ((PIC_SIZE[0] - im.width) // 2, (PIC_SIZE[1] - im.height) // 2))
    out = io.BytesIO()
    canvas.save(out, 'PNG', optimize=True)
    return out.getvalue()


def logo_art(env, game: str) -> tuple[bytes, bytes]:
    """(ICON0, PIC1) made from the game's logo in a loaded package: the logo fitted
    on black (assets.icon / color.icon) and the same twice its size on a black screen"""
    try:
        if game == 'color':
            from .color import extract as color
            icon = color.icon(env)
        else:
            from . import assets
            icon = assets.icon(env)
    except (ValueError, KeyError) as e:
        raise BuildError(str(e)) from None
    return icon, _backdrop(icon)


def preview_art(apk: str, game: str) -> tuple[bytes, bytes]:
    """logo_art of a package on disk, for the window's preview"""
    from .totm.unity import extract_unity
    import UnityPy
    raise_open_file_limit()
    with contextlib.redirect_stdout(io.StringIO()):
        try:
            env = UnityPy.load(extract_unity(apk))
        except SystemExit as e:
            raise BuildError(str(e)) from None
        return logo_art(env, game)


def fit_image(path: str, size) -> bytes:
    """a user image fitted to ICON0 / PIC1 size (as the build packs it)"""
    return _image(path, size, 'image')


class _Log(io.TextIOBase):
    """routes the extraction modules' prints to the log callback by line"""

    def __init__(self, log):
        self.log, self.buf = log, ''
        self.out, self.err = sys.stdout, sys.stderr   # the streams before the redirection

    def write(self, s):
        self.buf += s
        while '\n' in self.buf:
            line, self.buf = self.buf.split('\n', 1)
            if line.strip():
                with contextlib.redirect_stdout(self.out), contextlib.redirect_stderr(self.err):
                    self.log(line.rstrip())
        return len(s)


def check_inputs(opts: Options) -> Game:
    """validates opts and fills in what was left to the package (game, title,
    folder); returns the game"""
    if not opts.apk or not os.path.isfile(opts.apk):
        raise BuildError(f'the Android game not found: {opts.apk or "(not set)"}')
    if not zipfile.is_zipfile(opts.apk):
        raise BuildError(f'not an APK/XAPK: {opts.apk}')
    found = detect.identify(opts.apk)
    if not found or not found.ok:
        raise BuildError(f'{found.note if found else "not an Android package"}: {opts.apk}')
    if opts.game is None:
        opts.game = found.game
    if opts.game not in GAMES:
        raise BuildError(f'unknown game: {opts.game!r} (one of: {", ".join(GAMES)})')
    if found.game != opts.game:
        raise BuildError(f'{found.note}: not {detect.GAMES[opts.game]}: {opts.apk}')
    game = GAMES[opts.game]
    if opts.title is None:
        opts.title = game.title
    if opts.folder is None:
        opts.folder = game.folder
    if not opts.title.strip():
        raise BuildError('the title is empty')
    if not opts.folder or any(c in opts.folder for c in '/\\:*?"<>|') or opts.folder in ('.', '..'):
        raise BuildError(f'bad folder name: {opts.folder!r}')
    return game


def raise_open_file_limit():
    """UnityPy keeps every file it loads open, and a package with loose Data
    files (1.2.28: ~1700) passes the soft limit a desktop session gives a
    program (1024 on Linux, 256 on macOS): "Too many open files". The soft
    limit goes up to the hard one (macOS caps it at OPEN_MAX)."""
    try:
        import resource
    except ImportError:  # Windows: the C runtime allows 8192 handles
        return
    soft, hard = resource.getrlimit(resource.RLIMIT_NOFILE)
    want = hard if hard != resource.RLIM_INFINITY else 1 << 20
    if sys.platform == 'darwin':
        want = min(want, 10240)
    if soft == resource.RLIM_INFINITY or soft >= want:
        return
    try:
        resource.setrlimit(resource.RLIMIT_NOFILE, (want, hard))
    except (ValueError, OSError):
        pass


def build(opts: Options, log=print, step=lambda n, total, what: None) -> str:
    """Runs the whole build; returns the EBOOT.PBP path."""
    game = check_inputs(opts)
    raise_open_file_limit()
    total = 6
    engine = pbp.read_pbp(engine_eboot(opts.engine, opts.game))
    if not engine['DATA.PSP']:
        raise BuildError('the engine EBOOT.PBP has no program')
    work = tempfile.mkdtemp(prefix='totm_build_')
    sink = _Log(log)
    try:
        with contextlib.redirect_stdout(sink), contextlib.redirect_stderr(sink):
            extract = _color_entries if opts.game == 'color' else _totm_entries
            entries, env = extract(opts, work, log, step, total)
            art = logo_art(env, opts.game) if opts.auto_art else (b'', b'')

        step(4, total, 'game data')
        data = container.pack(entries)
        log(f'game data: {len(data) / 1048576:.1f} MiB in {len(entries)} entries')

        step(5, total, 'EBOOT.PBP')
        parts = dict(engine)
        parts['PARAM.SFO'] = pbp.make_sfo(opts.title.strip(), game.disc_id)
        parts['ICON0.PNG'] = _image(opts.icon, ICON_SIZE, 'icon') if opts.icon else art[0]
        parts['PIC1.PNG'] = _image(opts.background, PIC_SIZE, 'background') if opts.background else art[1]
        parts['PIC0.PNG'] = b''
        parts['DATA.PSAR'] = data
        out_dir = os.path.join(opts.out, opts.folder)
        os.makedirs(out_dir, exist_ok=True)
        eboot = os.path.join(out_dir, 'EBOOT.PBP')
        with open(eboot + '.part', 'wb') as f:
            f.write(pbp.write_pbp(parts))
        os.replace(eboot + '.part', eboot)
        if opts.data_file:
            with open(os.path.join(out_dir, game.data_file), 'wb') as f:
                f.write(data)

        step(6, total, 'done')
        log(f'written: {eboot} ({os.path.getsize(eboot) / 1048576:.1f} MiB)')
        log(f'copy the folder "{opts.folder}" to PSP/GAME/ on the memory stick')
        return eboot
    finally:
        shutil.rmtree(work, ignore_errors=True)
        sys.stdout.flush()


def _audio_banks(apk: str) -> dict:
    from .totm.audio import audio_banks
    fsb = {}
    for name, _, blob in audio_banks(apk):
        fsb.setdefault(name, blob)
    return fsb


def _totm_entries(opts: Options, work: str, log, step, total):
    """Tomb of the Mask: (data entries, the loaded package)"""
    from .totm import extract as totm_extract
    from .totm.unity import extract_unity
    import UnityPy
    from . import assets

    step(1, total, 'levels and arcade sections')
    try:
        rc = totm_extract.main(['totm_extract', opts.apk, work])
    except SystemExit as e:
        raise BuildError(f'level extraction failed: {e}') from None
    game_dir = os.path.join(work, 'TombOfTheMask')
    if rc or not os.path.isfile(os.path.join(game_dir, 'sections.bin')):
        raise BuildError('this APK is not Tomb of the Mask (no arcade sections)')
    with open(os.path.join(game_dir, 'game.pak'), 'rb') as f:
        game_pak = f.read()
    with open(os.path.join(game_dir, 'sections.bin'), 'rb') as f:
        sections = f.read()

    step(2, total, 'Android sounds')
    fsb = _audio_banks(opts.apk)

    step(3, total, 'art and strings')
    env = UnityPy.load(extract_unity(opts.apk))
    from .totm import economy
    from . import features
    try:
        econ = economy.extract(opts.apk)
    except SystemExit as e:
        raise BuildError(f'economy extraction failed: {e}') from None
    # what this APK has decides what goes in: an off feature's art is
    # left out and its tables are packed neutral (features.py)
    on = features.detect(econ, features.apk_sprite_names(env), log)
    try:
        entries = assets.build(env, fsb, log, on, economy.mask_art_names(econ),
                               economy.mask_clips(econ), opts.fan_translations)
        entries['economy'] = economy.pack(econ, log, on)
    except (ValueError, KeyError) as e:
        raise BuildError(str(e)) from None
    entries['game.pak'] = game_pak
    entries['sections.bin'] = sections
    return entries, env


def _color_entries(opts: Options, work: str, log, step, total):
    """Tomb of the Mask: Color (color/extract.py): (data entries, the loaded package)"""
    from .totm.unity import extract_unity
    import UnityPy
    from . import assets
    from .color import extract as color

    step(1, total, 'Android sounds')
    fsb = _audio_banks(opts.apk)
    step(2, total, 'unpacking the game')
    env = UnityPy.load(extract_unity(opts.apk))
    step(3, total, 'levels, art and sounds')
    try:
        entries = color.build(opts.apk, env, fsb, log, opts.fan_translations)
    except (ValueError, KeyError) as e:
        raise BuildError(str(e)) from None
    return entries, env
