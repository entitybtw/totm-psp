<div align="center">

# Tomb of the Mask PSP

**A fan port of Tomb of the Mask and Tomb of the Mask: Color to the Sony PSP**

**English** · [Русский](./README_RU.md) · [Deutsch](./README_DE.md) · [Español](./README_ES.md) · [Français](./README_FR.md) · [Italiano](./README_IT.md) · [Português](./README_PT.md) · [日本語](./README_JA.md) · [한국어](./README_KO.md) · [繁體中文](./README_ZH.md)

<br>

[![License: GPL-3.0](https://img.shields.io/badge/license-GPL--3.0-brightgreen)](./LICENSE)

</div>

<br>

The whole game runs natively on the PSP, written from scratch in C: the story
stages, the endless arcade, the masks and the shop, the chest wheel, missions,
revives and the settings, with the levels, art, music and sounds of the
original game.

**Tomb of the Mask: Color**, the painting spin-off, is a second game in the
same repository: its own engine, EBOOT and save, built by the same builder
from your copy of Color.

This is a non-commercial fan project. It is not affiliated with or endorsed by
Playgendary. **No game files are in this repository or in the releases.** The
builder makes the game from your own copy of the Android game, on your own
computer.

**Fully vibe-coded.** All of the code in this repository (the engine, the builder and the tools) was written by an AI coding assistant (Claude) under the maintainer's direction and testing.

## Contents

- [Features](#features)
- [Tested game versions](#tested-game-versions)
- [What you need](#what-you-need)
- [The builder](#the-builder)
  - [Download](#download)
  - [Building in the window](#building-in-the-window)
  - [Building from the command line](#building-from-the-command-line)
  - [All options](#all-options)
  - [What the builder does](#what-the-builder-does)
  - [Problems](#problems)
- [Installing on the PSP](#installing-on-the-psp)
- [Controls](#controls)
- [Saves and settings](#saves-and-settings)
- [Status](#status)
- [Building from source](#building-from-source)
- [Full credits](#full-credits)
- [License](#license)

## Features

- **The story:** all stages of your Android version (550 in 1.15.1, 300 in
  1.2.28) with stars, dots, their rewards and revives.
- **The endless arcade** with its traps, monsters, power-ups, zones and the
  start gates.
- **Masks, the shop and power-up upgrades**, the chest wheel, missions and
  levels, with the prices and timings read from your copy of the game.
- **Ten languages:** English, Russian, German, Spanish, French, Italian,
  Portuguese, Japanese, Korean and Traditional Chinese; the first run follows
  the PSP's system language, and the builder can add an optional Ukrainian
  fan translation.
- **Saves** on the memory stick, **60 fps** by default (30 fps in the
  settings).
- **Map scaling and pixel-perfect popups:** the level/map scale is x1/x2/x3
  in Tomb of the Mask and x1/x2/x3/Auto (default x2) in Color, with
  pixel-perfect integer cells; when a zoomed stage is larger than the
  viewport the camera follows the player, clamped to the stage edges. Color's
  Auto uses x2 when the whole stage fits and x1 otherwise. The popup size button
  switches between **x1** (the original release layout, the default, 1:1
  pixels) and **x2** (compact pixel-exact 2x layouts fitted to the 480 x 272
  screen).
- Runs on every PSP model, including the PSP-1000 (32 MB), and in PPSSPP.
- **Tomb of the Mask: Color:** all levels of three stages, painting the floor,
  the palettes, masks, revives, settings and the same languages (English by
  default; German, Spanish, French, Italian, Portuguese, Russian, Japanese,
  Korean, Chinese and Ukrainian with the builder's fan-translations option).

## Tested game versions

The port was made and tested with exactly these Android versions. **Use one of
them**: the builder refuses others (newer releases keep part of their data on
a server, older ones differ in format).

| Game | Version | Package |
|---|---|---|
| Tomb of the Mask | **1.15.1** (recommended) | `com.playgendary.tom` |
| Tomb of the Mask | **1.2.28** | `com.happymagenta.fromcore` |
| Tomb of the Mask: Color | **1.10.57** | `com.playgendary.tombpaint` |

## What you need

1. **The game for Android**: your own `.apk`, `.xapk` or `.apkm` file of one
   of the [tested versions](#tested-game-versions):

   | Version | Notes |
   |---|---|
   | TotM **1.15.1** (recommended) | 550 stages, 40 masks, wall switches |
   | TotM **1.2.28** | 300 stages, 16 masks, no wall switches; features the package lacks are hidden |
   | Color **1.10.57** | Tomb of the Mask: Color |

   Other versions are shown by the builder but not used.
2. **The builder** for your computer, from the
   [releases](https://github.com/entitybtw/totm-psp/releases/latest).
3. A PSP with custom firmware, or the PPSSPP emulator.

Nothing else: no keys, no extra project files, no internet connection during
the build.

## The builder

The builder is a converter. It reads the levels, art, sounds, fonts, texts and
balance data from your package and packs them, together with the PSP engine,
into one `EBOOT.PBP`. It is one program for both: run it without arguments
for the window, or with `build` / `scan` in a terminal.

### Download

| File | System |
|---|---|
| `totm-builder.exe` | Windows 10/11, 64-bit |
| `totm-builder-bin` | Linux x86-64 |
| `totm_builder-<version>-py3-none-any.whl` | any system with Python 3.10+ (`pip install` it) |

Each binary is a single file that needs nothing else installed. On Linux make it
executable first (`chmod +x totm-builder-bin`).

```sh
./totm-builder-bin                     # the window (totm-builder.exe: double click)
./totm-builder-bin build               # the command line: build from the package here
./totm-builder-bin --help              # every command and option
```

Below, `totm-builder` stands for the file of your system.

### Building in the window

1. Start the builder (without arguments it opens the window).
2. Pick the game with the **TOTM** / **TOTM-COLOR** buttons at the top.
3. Press **Find files** and pick the folder with your package, or choose the
   package file yourself. The window shows which game and version it found.
4. Optional: change the output folder, the title in the PSP menu or the folder
   name.
5. **Icon and background:** with **Make them from the game logo** on (the
   default) the builder takes the logo from your package, puts it on black and
   makes the icon (`ICON0`, 144×80) and the background (`PIC1`, 480×272); the
   preview shows both before the build. Your own images (fit to those sizes)
   replace them.
6. Press **BUILD**. The steps and their progress are shown in the window; a
   build usually takes less than a minute.
7. Press **Open folder** to see the result: a folder `TombOfTheMask` (or
   `TombOfTheMaskColor`) with `EBOOT.PBP` inside.

### Building from the command line

Put your package in a folder and run, in that folder:

```sh
totm-builder build
```

or name the file and the output folder:

```sh
totm-builder build --apk ~/Downloads/com.playgendary.tom_1.15.1.apk -o ~/psp
```

More examples:

```sh
totm-builder scan ~/Downloads                 # list the game files in a folder
totm-builder build --dir ~/Downloads          # look for the package there
totm-builder build --title "TotM" --icon my_icon.png
totm-builder build --no-input -q              # for scripts: never ask, print only the result
totm-builder gui                              # open the window
```

When a folder holds more than one usable package, the builder asks which one
to use (`--no-input` makes it fail instead).

### All options

`totm-builder build`:

| Option | Meaning | Default |
|---|---|---|
| `--apk FILE` | the package (`.apk` / `.xapk` / `.apkm`) | searched in `--dir` |
| `--dir DIR` | where to look for the package | the current folder |
| `-o`, `--out DIR` | output folder | the current folder |
| `--game totm\|color` | which game to build | the game the package is |
| `--title TEXT` | title in the PSP menu | `Tomb Of The Mask` |
| `--folder NAME` | folder name in `PSP/GAME` | `TombOfTheMask` |
| `--icon IMAGE` | `ICON0` picture, fit to 144×80 | the game logo on black |
| `--background IMAGE` | `PIC1` picture, fit to 480×272 | the game logo on a black screen |
| `--no-auto-art` | no icon / background from the logo, only the images given | off |
| `--engine EBOOT` | use another engine `EBOOT.PBP` | the bundled engine |
| `--data-file` | also write the data as a separate `TOTM.DAT` (emulator tests) | off |
| `--fan-translations` | include the fan translations (Tomb of the Mask: Ukrainian; Color: German, Spanish, French, Italian, Portuguese, Russian, Japanese, Korean, Chinese, Ukrainian) | off |
| `-v`, `--verbose` | show every extraction step | off |
| `-q`, `--quiet` | print only errors and the result path | off |
| `--no-input` | never ask; fail when no package is found | off |

Other commands: `totm-builder scan [DIR]`, `totm-builder gui`,
`totm-builder --version`, `totm-builder build --help`.

### What the builder does

1. **Checks the package**: game, version, that it is complete.
2. **Levels**: the story stages and the arcade sections.
3. **Sounds and music**: decodes the game's sound banks and resamples them for
   the PSP.
4. **Art, fonts and texts**: sprites, tile atlases and the glyph fonts of all
   ten languages (plus the optional Ukrainian fan translation), converted to
   PSP textures with palettes.
5. **Balance**: prices, power-ups, experience, missions and masks, read from
   the game's code and data. Features your version lacks are switched off.
6. **Packing**: one data file inside the `EBOOT.PBP`, with the icon and the
   title.

Everything happens in a temporary folder that is deleted afterwards; only the
finished `EBOOT.PBP` remains. The result is for your own PSP: do not share it,
it contains the game's files.

### Problems

- **"No game file found"**: point `--dir` or `--apk` at the file, or use
  **Find files** in the window. Split packages must be the whole `.xapk` /
  `.apkm`, not one of the `.apk` parts inside.
- **The version is listed but not used**: only the
  [tested versions](#tested-game-versions) are supported.
- **A build fails**: run it again with `-v` and open an issue with the output.

## Installing on the PSP

Copy the folder `TombOfTheMask` or `TombOfTheMaskColor` (with `EBOOT.PBP` inside) to `PSP/GAME/` on
the memory stick and start it from the Game menu. In PPSSPP, open that
`EBOOT.PBP`.

## Controls

| Button | Action |
|---|---|
| D-pad | Move; in menus, move between buttons |
| X | Press; press X twice in a stage for a shield |
| O | Back; in a stage, pause |
| START | Pause |
| L / R | Menu tabs |
| TRIANGLE | Chest |
| Analog stick | Cursor |

## Saves and settings

Progress, coins, masks and settings are saved on the memory stick as a normal
PSP save. **Settings** has: load, save and reset the progress; music; sound
effects; 60 fps (off = 30 fps); map size (x1, x2 or x3; 12, 24 or 36 px
cells); credits; the language (the first run follows the PSP's system
language; the button cycles through the ten languages, or eleven with the
Ukrainian fan translation). Color's **Settings** has the same controls except
the map scale is x1 (12 px cells), x2 (the default, 24 px cells), x3 (36 px
cells) or Auto (x2 when the whole stage fits, x1 otherwise); a zoomed stage
larger than the viewport follows the player with the camera clamped to the
stage edges. Both games also have a popup size button: **x1** (the default)
keeps the exact original release layout at 1:1 pixels, and **x2** draws crisp
integer-doubled popups with compact reflow that fits the 480 x 272 screen.
The free chest's cooldown is kept in the save. Color builds in English by default, and the builder's
fan-translations option adds German, Spanish, French, Italian, Portuguese,
Russian, Japanese, Korean, Chinese and Ukrainian.

The saves are in `PSP/SAVEDATA/` from the root of the storage the game runs
from (the memory stick, or a PSP Go's internal storage):

| Game | Save folder |
| --- | --- |
| Tomb of the Mask | `PSP/SAVEDATA/TOMBOFTHEMASK/` (`PROGRESS.TXT`, `ARCADE.BIN`) |
| Tomb of the Mask: Color | `PSP/SAVEDATA/TOMBOFTHEMASKCOLOR/` (`PROGRESS.TXT`) |

## Status

**Complete.** Every screen, mode and mechanic of the original game is ported;
all 550 story stages are cleared by an automated route test, and the game has
been played from start to end in PPSSPP and on a real PSP-1000. A few details
differ on purpose because of the PSP screen (for example the water on the
title screen). Bugs and ideas are welcome on the
[issue tracker](https://github.com/entitybtw/totm-psp/issues).

**Tomb of the Mask: Color** is ported as a separate engine in the same
repository: its levels, painting, palettes, masks, revives, the menus and
settings run from your copy of Color 1.10.57. Notes on it:
[docs/COLOR.md](docs/COLOR.md).

## Building from source

You need the [pspdev](https://github.com/pspdev/pspdev) toolchain, a C
compiler, Python 3.10+ and, for the PSP tests, PPSSPP.

```sh
python3 -m venv .venv && .venv/bin/pip install -e builder
make engine                  # the engine alone: build/engine/EBOOT.PBP (no game data)
make engine-color            # the Color engine: build/color/EBOOT.PBP
make game APK=<package>      # the complete game through the builder
make test                    # host tests (rules, levels, economy, builder)
make test-psp                # boot test in headless PPSSPP
```

`APK` is looked up in `~/totm-assets` first (change it with `ASSETS_DIR`).
To make the stand-alone builder for your system (`dist/totm-builder-bin`
or `dist/totm-builder.exe`, plus the wheel):
`make builder-dist`.

Developer documentation: [docs/README.md](docs/README.md) (layout and
architecture), [docs/BUILDER.md](docs/BUILDER.md) (the builder in detail),
[docs/TESTING.md](docs/TESTING.md) (every test and what it proves).

## Full credits

### Game and references

- **[Tomb of the Mask](https://play.google.com/store/apps/details?id=com.playgendary.tom)** by Playgendary: the original game. Its levels, art, fonts, music, sounds and texts are read from your copy of the Android release.
- **[Tomb of the Mask](https://scratch.mit.edu/projects/996379166)**, the project by **JloAu** ([TurboWarp](https://turbowarp.org/996379166)): the behaviour, menus and story flow that this port first followed.
- **[NumPlay](https://github.com/Mason363/NumPlay)** by **Mason363** (GPL-3.0): the stage and arcade rules in `src/arcade/`.
- **[Tomb of the Mask on Funox](https://funox.com/en/game/tomb-of-the-mask)** (the Unity WebGL version): a reference for the layouts, popups, shop, chest wheel and transitions.
- **[Tomb of the Mask: Color on pg.io](https://pg.io/game/totm2)**: the reference for the Color port.

### Engine (PSP)

- **[pspdev / PSPSDK](https://github.com/pspdev/pspdev)**: the toolchain, the SDK libraries (`sceGu`, audio, controls, power, RTC) and the EBOOT packaging.
- **[stb_vorbis](https://github.com/nothings/stb)** by Sean Barrett (public domain / MIT): the music decoder, vendored as `tools/vendor/stb_vorbis.c`.

### Builder

- **[UnityPy](https://github.com/K0lb3/UnityPy)** by K0lb3: reads the Unity assets of the Android package.
- **[fmod_toolkit](https://github.com/K0lb3/fmod_toolkit)** by K0lb3, with the FMOD library: decodes the game's FSB5 sound banks.
- **[Pillow](https://python-pillow.org)**, **[NumPy](https://numpy.org)**: image and sample processing.
- **[python-soundfile](https://github.com/bastibe/python-soundfile)** (libsndfile) and **[python-soxr](https://github.com/dofuuz/python-soxr)** (libsoxr): Vorbis encoding and resampling of the audio.
- **[Rich](https://github.com/Textualize/rich)**: the command-line output.
- **[PySide6 / Qt for Python](https://doc.qt.io/qtforpython-6/)**: the builder window.
- **[PyInstaller](https://pyinstaller.org)**: the stand-alone builder packages.

### Research and testing

- **[PPSSPP](https://www.ppsspp.org)**: the emulator used for development and the headless boot test (`make test-psp`).

## License

[GNU GPL v3.0](./LICENSE): the arcade rules come from GPL-3.0 code, so the
port as a whole is GPL-3.0. The game's own files are not covered and are not
distributed here.

Tomb of the Mask and Tomb of the Mask: Color are trademarks of their
respective owners and are used here only to name the games this port works
with. Rights holders with a concern: please [open an issue](https://github.com/entitybtw/totm-psp/issues).
