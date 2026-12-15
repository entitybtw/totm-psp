# totm-color — design

The second game, a second engine beside the first. Status: engine skeleton
and builder path working (C0–C3), gameplay and screens in progress; the work
items live in `docs/NEXT.md` (C0–C6).

## Goal

A native PSP build of the Color version, with its own `EBOOT.PBP` and its own
save folder, sharing the proven layers of the first port: renderer, audio,
container reader, resource reader, input, save.

## What "porting Color" means here

The same model as the first port: the engine is new C code, the builder is a
converter, and the maintainer supplies the game files.

- Colour's levels, art, audio and text are read at build time from the
  maintainer's own copy and packed into a personal EBOOT. Nothing is committed.
- "Study the XAPK / the WebGL build" means: read the maintainer's own copy to
  learn the formats and the behaviour, and write notes — not copy files.
- "Recreate a screen" means: write new rendering and logic code with the same
  behaviour. No original code, no shipped assets.
- The engine and builder stay GPL-3.0 and carry no game content (R3).

## Inputs

| Input | Path | Role |
|---|---|---|
| Android XAPK | `~/totm-assets/tomb-of-the-mask-color-1-10-57.xapk` | Builder input. Package `com.playgendary.tombpaint`. |
| WebGL build | <https://pg.io/game/totm2> | Behaviour/UI reference only. Never a builder input. |

Both are the maintainer's own files, kept outside the tree (`ASSETS_DIR`).

## Architecture

Decided (C0): the platform layer (renderer, audio, music, data container,
resource reader, input, save) stays in `src/` and is shared; Color's own code
is in `src/color/` with its own `main.c`, ELF, EBOOT and save folder
(`TOMBOFTHEMASKCOLOR`). Movement, traps and timing reuse `src/arcade/`.
Shared-file edits are additive: the first game's engine is never changed in
behaviour. One Makefile: `make engine-color`, `make game-color COLOR_APK=...`,
`make test-color`, `make test-psp-color`, `make test-eboot-color`.

## Builder

`builder/totm_builder/` builds either game (`build.GAMES`: default title,
folder, bundled engine, data file name, disc id per game):

- `detect.py` recognises the package and its version
  (`com.playgendary.tom` vs `com.playgendary.tombpaint`);
- `color/extract.py` reads Color's levels, palettes, masks, sprites, sounds and music
  into the data container (`COLOR.DAT` / `DATA.PSAR`); `color_strings.json`
  supplies the port's own GPL-3.0 UI translations for the ten package locales
  plus the optional fan `uk`, and the `CFNT` font is extended with the glyphs
  those strings need;
- the GUI has two tabs, `TOTM` and `TOTM-COLOR`, each remembering its own
  package, title, folder, images and engine; the CLI takes `--game totm|color`
  and otherwise builds the game the package is;
- the bundled engines are `resources/engine/` and `resources/engine-color/`
  (`builder/packaging/build.sh` copies both);
- builder tests cover detection, the reader and the game selection.

## Stage view and HUD

Color stages are drawn at a 24 px cell (map size 2): twice the 12 px art
cell, the largest whole multiple that fits a 13-column stage across the
480 px screen and the only size that stays pixel-exact with nearest
sampling (18 px would draw the art's texels 1.5 px). The whole stage is
centred horizontally. The HUD is packed into the top 32 rows (size-16 level
label, 12 px stage dots), leaving a 240 px viewport (`VIEW_TOP HUD_BOTTOM`,
`VIEW_BOTTOM 272`). A stage of up to 10 rows is centred whole in the
viewport; a taller stage scrolls vertically with the player, clamped to the
stage's bottom and top edges (`camera_on_player()` in `src/color/game.c`),
with the camera snapped to whole pixels by `src/common/arcade_view.c`.
`color_view_half()` reports the actual viewport half-height in game units
so off-screen traps and effects use the same view as the renderer. All
348 stages fit horizontally; 241 fit whole vertically, 107 scroll.

## Localization

Color ships no language TextAssets; its `CUI3` entry carries only English
labels and congrats. The builder's
`builder/totm_builder/color_strings.json` holds the port's own GPL-3.0
translations of all Color UI text (36 keys: labels, congrats, prompts, popup
buttons, credits, save/load). A default build packs English only, as the
package ships. With `--fan-translations` (the GUI's "Include fan
translations" check box) every language of TotM 1.15.1 (`de`, `es`, `fr`,
`it`, `pt`, `ru`, `ja`, `ko`, `zh-CHT`) and Ukrainian (`uk`) are added as fan
translations and can be switched in the settings popup. They are packed in the shared
`tables` (`TBL2`) entry and read with `src/common/lang.c`; the package's
English `CUI3` text stays as the fallback. The baked `CFNT` font keeps the
package's Latin/Cyrillic glyphs and adds CJK glyphs from the package's
`hm_pxl_01_ch-Regular`/`hm_pxl_01_kr-Regular` fonts and the eight Ukrainian
glyphs drawn by `lang_art._uk_glyphs()`. CJK glyphs are halved at scale 2+
in `src/platform/gfx.c`, as in TotM. Color's `ch` font carries simplified
glyphs only, so `zh-CHT` uses the Chinese glyphs the font actually has.

The settings popup has a language row that cycles the available languages
and saves `lang <code>` as the seventh token of `PROGRESS.TXT`; an old save
without the token or a first run without a save follows the PSP system
language (unsupported system languages map to English). The settings popup
was widened to 228 x 152 and the text popups to 220 px for the translated
strings. With English only the row just shows `ENGLISH`. `make
color-data-fan` builds the fan data; `make test-psp-color-lang TEST_LANG=...`
boots the Color test on it in a chosen language and `make
test-psp-color-fan` in `uk`.

## Gameplay scope

TBD in C1, after the format and behaviour notes exist. Expected deltas from
the first game: painted-tile state per cell, colour identities, win conditions
based on painting, and possibly different UI screens and progression. Mask and
arcade systems are kept only if the data shows they exist in Color.

## Open questions

- C0: shared module vs separate engine directory; how the Makefile and tests
  are split.
- C1: level format and whether the same `TOTMDAT` container is reused.
- C1: which systems (masks, shop, missions, arcade) exist in Color at all.
- Localisation: which languages the Color build ships.
- Saves: folder name and whether save data can be shared with the first game
  (assume no; separate folder).

## Done criteria

Boot test in PPSSPP (`make test-psp-color`) plus host tests, screens compared
against the reference, and a real PSP-1000 run by the maintainer. As with the
first game, a boot test alone proves nothing about gameplay or parity.
