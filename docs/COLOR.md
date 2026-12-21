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

The HUD keeps its full size at twice the canvas: the size-16 level label's
centre is row 16 and the 24 px stage dots' centre is row 44 with 30 px
spacing (`HUD_LABEL_Y`, `HUD_DOTS_Y` in `src/color/hud.h`), leaving the
viewport rows 60..272 (`HUD_BOTTOM`, `VIEW_TOP HUD_BOTTOM`, `VIEW_BOTTOM
272`).

Settings has a level scale: **x1**, **x2** (the default), **x3** or **Auto**
(12, 24 or 36 px a cell). Only pixel-perfect integer map sizes are used;
fractional sizes would make art texels uneven. When a stage is larger than
the 480 x 212 px viewport at the chosen fixed scale, the camera follows the
player and is clamped to the stage edges (`[-TT/2, (w-1)*TT + TT/2]` on both
axes); when it fits it is centred (`camera_on_player()` in `src/color/game.c`).
**Auto** uses x2 when the whole stage fits the viewport at x2 (6 of the 348
stages), and x1 otherwise; every stage fits whole at x1. `color_view_half()`
reports the actual viewport half-height in game units so off-screen traps and
effects use the same view as the renderer. The setting is saved as
`levelscale` (`0` Auto, `1` x1, `2` x2, `3` x3; default `2`; older saves
without the token load as x2). The Settings map button cycles
x1 -> x2 -> x3 -> Auto -> x1.

Color popups — the settings, credits, load and save windows and the revive
screen — are pixel-exact. The Settings popup's size button switches them
between **x1** (the original release layout, the default, 1:1 pixels) and
**x2** (integer 2x pixel-exact scaling). At x2 the settings, credits, load and
save boxes keep their original layouts doubled (settings 124 x 129 -> 248 x
258 in English, up to 342 x 258 for wider translated labels; credits
190 x 108 -> 380 x 216; load up to 202 x 84 -> 404 x 168; saved up to
193 x 46 -> 386 x 92); the full-height revive screen uses a compact 2x
reflow with a 304 x 184 time bar, wallet above, close below and 2x art/text.
Graphics use `dr_scene_zoom`, text uses `gfx_text_zoom` and hit zones follow
the same integer transform; the dim layer, mask rows and cursor stay
unscaled. The choice is saved as `popupscale` (`1` or `2`, default `1`; old
saves without it load as `1`).

## Localization

Color ships no language TextAssets; its `CUI3` entry carries only English
labels and congrats. The builder's
`builder/totm_builder/color_strings.json` holds the port's own GPL-3.0
translations of all Color UI text (39 keys: labels, congrats, prompts, popup
buttons, credits, save/load, and the map / popup scale labels). A default build packs English only, as the
package ships. With `--fan-translations` (the GUI's Color check box
"Include fan translations (German, Spanish, French, Italian, Portuguese,
Russian, Japanese, Korean, Chinese, Ukrainian)") every language of TotM 1.15.1
(`de`, `es`, `fr`, `it`, `pt`, `ru`, `ja`, `ko`, `zh-CHT`) and Ukrainian
(`uk`) are added as fan translations and can be switched in the settings popup.
They are packed in the shared
`tables` (`TBL2`) entry and read with `src/common/lang.c`; the package's
English `CUI3` text stays as the fallback. The baked `CFNT` font keeps the
package's Latin/Cyrillic glyphs (including the source's quarter-turned
`flipped` glyphs such as `Ы`, which are rotated upright before resampling)
and adds CJK glyphs from the package's
`hm_pxl_01_ch-Regular`/`hm_pxl_01_kr-Regular` fonts and the eight Ukrainian
glyphs drawn by `lang_art._uk_glyphs()`. CJK glyphs are halved at scale 2+
in `src/platform/gfx.c`, as in TotM. Color's `ch` font carries simplified
glyphs only, so `zh-CHT` uses the Chinese glyphs the font actually has.

The settings popup has four compact rows: load / save / reset; music /
sound / 60 fps; map scale / popup size; credits and the language button
sharing the last row. It is 124 x 129 pixels at 1x in English, growing only
wider when a translated label or the language name needs it (German and
Ukrainian settings are the widest). Credits, load and save popups keep the
190 px width and grow only for a longer translated line. The language button
cycles the available languages and saves `lang <code>` as the seventh token
of `PROGRESS.TXT`; an old save without the token or a first run without a
save follows the PSP system language (unsupported system languages map to
English). The eighth token is `levelscale` (`0` Auto, `1` x1, `2` x2,
`3` x3, default `2`); old saves without it load as x2. The ninth token is
`popupscale` (`1` or `2`, default `1`). With English only the language button just shows
`ENGLISH`. `make color-data-fan` builds the fan data; `make
test-psp-color-lang TEST_LANG=...` boots the Color test on it in a chosen
language and `make test-psp-color-fan` in `uk`.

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
