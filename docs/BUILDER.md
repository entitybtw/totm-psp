# The builder

`builder/totm_builder/` turns the user's own Android package of the game into a
complete `EBOOT.PBP`. It is a converter: it ships no game content, it reads the
package on the user's machine and packs what the engine needs next to the
engine binary. Its only input is the package (APK); there is no other project
or asset file.

Two games, two engines (see `docs/COLOR.md`):

| `--game` | Package | Engine EBOOT | Data file | Disc ID | Default folder |
|---|---|---|---|---|---|
| `totm` | Tomb of the Mask 1.15.1 (`com.playgendary.tom`), 1.2.28 (`com.happymagenta.fromcore`) | `resources/engine/EBOOT.PBP` | `TOTM.DAT` | TOTM00001 | `TombOfTheMask` |
| `color` | Tomb of the Mask: Color (`.xapk`) | `resources/engine-color/EBOOT.PBP` | `COLOR.DAT` | TOTM00002 | `TombOfTheMaskColor` |

Supported versions are listed in `detect.py` (`SUPPORTED`); other versions are
reported and refused. Accepted files: `.apk`, `.xapk`, `.apkm`.

## CLI

```sh
python -m totm_builder build [--apk PKG] [--dir DIR] [--game totm|color] [-o OUT]
                             [--title T] [--folder F] [--icon IMG] [--background IMG]
                             [--engine EBOOT] [--data-file] [--fan-translations] [-v | -q] [--no-input]
python -m totm_builder scan [DIR]   # list the game files found in a folder
python -m totm_builder gui          # open the window
```

- Without `--apk` the builder looks in `--dir` (default: the current folder)
  and asks which file to use when there is more than one; `--no-input` makes
  it fail instead.
- `--game` is detected from the package when left out.
- `--engine` uses another engine EBOOT (the Makefile passes the freshly built
  `build/engine/EBOOT.PBP`); the default is the one bundled in `resources/`.
- `--icon` (fit to 144x80) and `--background` (fit to 480x272) replace
  ICON0/PIC1. By default (`auto_art`, `--no-auto-art` to turn off) both are made from the game logo on black (`build.logo_art`); the window previews them.
- `--data-file` also writes the data container as `TOTM.DAT` / `COLOR.DAT`
- `--fan-translations` packs the project's original GPL-3.0 fan translations:
  for Tomb of the Mask the Ukrainian `fan_translations.json` as an extra
  `uk` language; for Color (English only by default, as its package) every
  language of TotM 1.15.1 (`de`, `es`, `fr`, `it`, `pt`, `ru`, `ja`, `ko`,
  `zh-CHT`) plus `uk` from `color_strings.json`, switchable in the Color
  settings. The window has the same check box next to the EBOOT, labelled per
  tab: "Include fan translations (Ukrainian)" for Tomb of the Mask and
  "Include fan translations (German, Spanish, French, Italian, Portuguese,
  Russian, Japanese, Korean, Chinese, Ukrainian)" for Color; the emulator
  tests read it from there.
- Developer tools are subcommands too (`devtools.TOOLS`): `extract`, `economy`,
  `color-data`, `levels`, `manifest`, `il2cpp-enums`, `il2cpp-methods`,
  `il2cpp-consts`, `il2cpp-serial`. Each parses its own arguments; run one
  without arguments for its usage. The Makefile uses `extract`, `economy` and
  `color-data`.

The result is `OUT/FOLDER/EBOOT.PBP`; copy the folder to `PSP/GAME/`.

From the repository: `make game APK=<pkg>` (TotM, output `build/game/`) and
`make game-color COLOR_APK=<xapk>` (output `build/game-color/`). `APK`
defaults to the first `com.playgendary.tom_*.apk`, then any `*.apk`, in
`ASSETS_DIR` (`~/totm-assets`), then in the repository root.

## GUI

`gui.py` / `gui_window.py` (PySide6): the same options in one window; the
Qt widgets are imported only when the window opens, so the CLI needs no display. "Find files" scans a
folder, the fields map to the CLI options, BUILD runs the same `build()` in a
worker and shows its steps; "Open folder" opens the output. The window title
follows the detected game.

## What a TotM build does (`build.py`)

1. **Levels and arcade sections** — `totm/extract.py` reads the story stages
   into `game.pak` and the arcade sections into `sections.bin`.
2. **Sounds** — the FMOD banks of the package (`audio.py`, FSB5 through
   fmod_toolkit), resampled and packed for the engine's mixer.
3. **Art and strings** — Unity assets through UnityPy:
   - `totm/economy.py` reads the balance data (prices, power-ups, XP, missions,
     masks) from the package's metadata tables and serialized settings;
     `data/economy/*.json` holds the same numbers for the host tests.
   - `features.py` decides which features this package has (for example wall
     switches, absent in 1.2.28); art of a missing feature is left out and
     its tables are packed neutral.
   - `assets.py` builds `res.pak` (UI and arcade sprites, the tile atlas, the
     glyph font, mask frames, CLUT palettes), `totm/lang_art.py` the UI strings of
     every language (`port_strings.json` only for the few port texts the
     package has no key for; `fan_translations.json` adds the optional `uk`
     language when the fan-translations option is on), `totm/roulette_art.py` /
     `totm/splash_logos.py` the wheel and intro art.
4. **Game data** — `container.py` packs every entry into one container
   (`TOTMDAT1`).
5. **EBOOT.PBP** — `pbp.py` writes PARAM.SFO, ICON0, PIC1 and the engine's
   PSP section, and puts the container in `DATA.PSAR`. The engine reads its
   data from there (or from `TOTM.DAT` next to the ELF in tests).

A Color build (`color/extract.py`) follows the same steps with its own reader:
levels, palettes, masks, sprites, sounds and music, plus the `font`, `ui` and
`tables` entries. `color_strings.json` supplies the port's GPL-3.0 UI strings
(English by default; the TotM 1.15.1 languages and `uk` with fan translations on); the `CFNT` font is
extended with the glyphs those strings need.

Work files go to a temporary folder and are deleted afterwards; the output
EBOOT is written as `.part` and renamed, so a failed build leaves no broken
EBOOT behind.

## Packaging

`make builder-dist` (= `builder/packaging/build.sh`) copies both engine EBOOTs
into `builder/totm_builder/resources/`, builds a venv and writes to `dist/`:

- the wheel and source archive (`pip install`, entry point `totm-builder`);
- one PyInstaller `--onefile` binary for the OS it runs on (entry
  `packaging/entry.py`): `dist/totm-builder-bin` (Linux),
  `dist/totm-builder-macos` (macOS), `dist/totm-builder.exe` (Windows, run the
  script from Git Bash). Without arguments it opens the window; `build` /
  `scan` run in the terminal.

It needs `make engine` and `make engine-color` first. The packages contain the
engines and the builder only, no game content.

## Tests

`make test-builder` (`test/builder_test.py`): container and PBP layout,
detection, res.pak packing, palettes, strings. Tests that need a package skip
when none is present. `make test-apk-versions` cross-checks the supported
versions. See `docs/TESTING.md`.
