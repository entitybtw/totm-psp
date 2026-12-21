# Changelog

## 0.2.0 — 2026-12-21

An update to the PSP port and the builder. No game files are included:
the builder still makes the game from your own copy of the Android package.
Compared with 0.1.0 this update brings Color's localization and scaling, map
and popup size settings in both games, fan translations, chest, font,
rendering and startup glitch fixes, deterministic builder output, and a large
refactoring of the engine and builder sources.

### Both games

- **Startup glitches fixed:** the display is taken over (`gfx_init()`) before
  game data loads and both VRAM colour buffers are cleared before the display
  is switched on, so on a real PSP the first frames no longer show the
  previous program's picture or leftover framebuffer noise.

### Tomb of the Mask: Color

- **Localization:** Color UI text now has our own GPL-3.0 translations for all
  ten Tomb of the Mask locales (English, Russian, German, Spanish, French,
  Italian, Portuguese, Japanese, Korean, Traditional Chinese) plus an optional
  Ukrainian fan translation. A normal Color build is English only, as the
  package ships; the builder's fan-translations option adds the other ten
  languages. Color's settings popup has a language button, the choice is saved
  as `lang <code>` in `PROGRESS.TXT`, and a first run / old save follows the
  PSP system language.
- **Fonts:** the Color font is extended with the needed CJK and Ukrainian
  glyphs; CJK text is half-scaled at large sizes. The quarter-turned Cyrillic
  glyphs in the package font (for example `Ы` and `-`) are now rotated upright
  before resampling, fixing garbled Russian text in settings, credits, load and
  revive screens.
- **Map scale:** Color Settings now offers x1 (12 px cells), x2 (24 px cells,
  default), x3 (36 px cells) and Auto (x2 when the whole stage fits the
  viewport, x1 otherwise). Every mode uses integer pixel-perfect cells; when a
  zoomed stage is larger than the 480 x 212 viewport the camera follows the
  player and is clamped to the stage edges. Saved as `levelscale`.
- **Popup size:** Color Settings switches popups between x1 (the original
  release layout at 1:1 pixels, default) and x2 (crisp integer 2x layouts that
  fit the 480 x 272 screen, with compact reflows for the settings and revive
  windows). Drawing, text and hit zones follow the same integer transform.
  Saved as `popupscale`.
- **Fix:** popup clipping now uses the correct scissor rectangle, so content in
  the Color settings, credits, load, save and revive popups no longer bleeds
  outside its clipping area.
- **Saves and audio:** settings, credits, progress load/save/reset, music,
  sound and 60/30 fps now live in dedicated save/audio/navigation modules;
  translated popup layouts grow only as far as their labels need.

### Tomb of the Mask

- **Map size setting:** Settings gained a map-size button (x1, x2 or x3; 12,
  24 or 36 px cells; default x2) saved as `zoom=`. Zoomed stages that exceed the
  viewport scroll with the player and clamp to the stage edges.
- **Popup size setting:** Settings gained a popup-size button: x1 keeps the
  exact original release layout (default), x2 draws compact pixel-exact 2x
  popups fitted to the 480 x 272 screen (pause, revive, no-coins, results,
  stage info, missions, chest, wheel, reward, new level). Saved as
  `popupscale`; old saves default to x1.
- **Free chest fixed:** the free-chest cooldown, timestamp and wheel plays are
  now saved and normalized correctly (`progress_defaults()` resets them; old
  `chestwait` saves are migrated). The game writes the save when the cooldown
  ends or the clock is corrected, so closing the game no longer gives or loses
  a free spin. The chest countdown text wraps and fits long translations.
- **Translations:** the first run now follows the PSP's system language; the
  builder can add an optional Ukrainian fan translation with the eight extra
  Ukrainian glyphs drawn on the package font grid at build time.
- **Rendering and gameplay fixes:** close-brick behaviour and the
  half-transparent top mask now match the original; the chest wheel's `Wheel_1`
  quadrants are mapped correctly; pointer navigation uses one shared D-pad
  nearest-button search in both games.
- **Power/sleep:** arcade progress is saved when the PSP goes to sleep and the
  CPU speed is restored to 333 MHz on resume.

### Builder

- **Version 0.2.0** with the updated TotM and Color engines bundled.
- **Deterministic output:** aliases are sorted, palette ties break
  deterministically, packing order is fixed and OGG output has stable serial
  numbers and CRCs, so the same package and builder version produce
  byte-identical data and EBOOTs across runs and Python hash seeds.
- **Fan translations option:** `--fan-translations` (CLI) and the "Include fan
  translations" check box (GUI). For Tomb of the Mask it adds Ukrainian; for
  Color it adds German, Spanish, French, Italian, Portuguese, Russian,
  Japanese, Korean, Chinese and Ukrainian. The GUI caption follows the active
  game tab.
- **Color data:** `color_strings.json` supplies the port's GPL-3.0 UI text,
  packed in the shared `TBL2` tables entry; the `CFNT` font is extended with
  CJK and Ukrainian glyphs; `make color-data-fan` builds the fan-translation
  data.
- **GUI fixes:** the selected game tab is readable in both dark and light
  themes, the check boxes are painted by a custom crisp control, and the Qt
  window code moved to `gui_window.py` so the command line works without a
  display or Qt import.
- **Packaging:** rebuilt `totm-builder-bin` (Linux x86-64), `totm-builder.exe`
  (Windows 64-bit), the Python wheel and the source archive. The wheel and
  sdist include both updated engines.

### Refactoring

- **Engine source layout:** `src/` was reorganized into `src/platform/`,
  `src/common/`, `src/totm/`, `src/arcade/` and `src/color/`. The monolithic
  TotM front end (`app.c`) was split into focused `app_*.c` modules (stage,
  home, map, popup, roulette, intro, HUD, screen, save, audio, tasks, draw,
  backdrop), with live stage state separated from the shared app struct.
- **Shared layers:** one platform layer for save writing, frame dumps,
  HOME/sleep setup, graphics, audio/music/sfx and data loading serves both
  engines; shared arcade rules, economy, masks, progress, UI widgets, text
  rendering and pointer navigation live in `src/arcade/` and `src/common/`.
  Color's save, navigation and audio code was split into `save.c`, `nav.c`
  and `audio.c`. The reference Engine port is no longer linked into the EBOOT,
  dead code and unused exports were removed, and fast-math helpers are explicit.
- **Builder refactoring:** the Python package was reorganized into `totm/`,
  `color/` and `il2cpp/` subpackages with one package reader, package-relative
  imports (no `sys.path` hack), developer tools as CLI subcommands, a shared
  `data_path()` helper and audio `trim_silence()`; the Qt window was split into
  `gui.py` + `gui_window.py` with Qt imported only when the window opens, so the
  CLI works without a display.
- **Build and tests:** the PSP build uses `-Werror`, host tests use one
  `host_test` rule with gnu11, `-Wall -Wextra` and ASan/UBSan. Tests were
  extended and hardened (31 builder tests plus all host tests), boot tests pin
  their time sources, and frame-dump references are compared byte for byte.
  New tests cover deterministic builder output, Color strings/font glyph
  extraction, the 348 Color stages and Auto/fixed cameras, x1/x2 popup hit
  zones, the free-chest save/cooldown, and UI languages in the PPSSPP boot
  tests.

### Verification

- Verified with `make test`, `make test-color`, `make engine`,
  `make engine-color`, PPSSPP boot tests for both games (including tested
  languages and fan translations), EBOOT boot tests and frame reference
  comparisons (0 mismatches). The new scaling, popup, chest and Color features
  still need verification on a real PSP-1000.

## 0.1.0 — 2026-12-12

First public release: the Tomb of the Mask port (story, arcade, masks, shop,
chest wheel, missions, settings, ten languages, saves) and an early Tomb of
the Mask: Color port, with the Windows/Linux/Python builder.
