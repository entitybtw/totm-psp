# Testing

Every check, what it needs, and what a pass does and does not prove.

## Inputs

Most checks need data extracted from the user's own package; none of it is in
the repository. Prepare it once (and again after a builder change):

```sh
make engine
make test-data APK=<pkg>     # build/TombOfTheMask/{game.pak,sections.bin}, build/test/TOTM.DAT
```

`APK` defaults to the package in `ASSETS_DIR` (`~/totm-assets`). Host tests
link `build/economy.c`, generated from `data/economy/com.playgendary.tom-1.15.1.json`
(numbers only), so they run the 1.15.1 balance whatever `APK` is.
Host tests use `HOST_CC` (default `cc`); builder tests use `PYTHON`
(default `.venv/bin/python`). The PSP checks need pspdev (`PSPDEV`) and
`PPSSPPHeadless` on `PATH`.

## `make test` — host tests

| Target | What it checks |
|---|---|
| `test-levels` | Every level in `game.pak` has sane dimensions, RLE runs and one spawn (`tools/test_android_levels.py`). |
| `test-arcade` | Arcade start checks and NumPlay's bot run on the extracted sections; the run hash must equal NumPlay's reference (`0x93b0be5c`). Also the mask animation states. |
| `test-engine` | `src/totm/engine.c` (the reference Engine port, not linked into the EBOOT) loads and steps every story stage without non-finite positions. |
| `test-stages` | NumPlay's route-search bot clears every stage NumPlay itself clears (0..199 minus its known misses). |
| `test-story` | Every story stage of the package is clearable on the real rules (death on) by a best-first route search; the route is replayed. ~1 min, up to ~2.5 GB: do not run in parallel. |
| `test-view` | Every sprite name `arcade_view.c` asks for, over all stages and arcade runs, exists in the build's `res.pak`. Needs `build/test/TOTM.DAT`. |
| `test-anylevel` | Any level data (other versions, Color, unknown tiles, random grids) loads and plays under ASan/UBSan. Extra paks: `ANYLEVEL_PAKS=...`. |
| `test-tiles` | Which tile values stages leave after `tm_start`, and that the view has art for each. |
| `test-switch` | Wall switches and switchers. |
| `test-ball` | Light balls: what stops them (wall layer only; they pass closed timer walls). |
| `test-economy` | The packed balance data as the engine loads it, against 1.15.1 values; with an `APK` and `.venv`, also that `data/economy` equals a fresh extraction. |
| `test-builder` | `test/builder_test.py`: container, PBP, detection, res.pak, palettes, strings. Package-dependent cases skip without a package. |

A pass proves the rules and the data hold together on the host. It does not
prove anything about rendering, timing or memory on a PSP.

## Longer and optional checks

| Target | What it checks |
|---|---|
| `test-sections` | Every arcade section (plain and mirrored) is climbed by the bot when forced as the first section. ~20 s; not in `make test`. |
| `test-apk-versions` | Every package in the repository root re-extracts to the checked-in `data/level-versions` and `data/economy` JSON. |
| `usage` | Boot run with `TOTM_USAGE`: lists the `res.pak` sprites drawn (`USE C`) and lookups that found nothing (`MISS C`) in `build/test/usage.log`. |

## PSP checks (PPSSPPHeadless)

| Target | What it does |
|---|---|
| `test-psp` | Builds the engine with `TOTM_BOOT_TEST` and boots it with `build/test/TOTM.DAT` next to the ELF. A scripted walk goes through the screens (menus, story, arcade, pause, shop, popups, the map scale and popup size actions, x1 and compact x2 popup screenshots with a real click on the x2 pause button, the free-chest save/load/cooldown probes), prints probe lines and screenshots, and must end with `TOTM_BOOT_PASS` and no `TIMEOUT`. Log: `build/test/boot-test.log`. |
| `test-lang TEST_LANG=ru` | The same walk with the UI in another language (`ru`, `ja`, `ko`, ...). |
| `test-eboot` | The engine EBOOT with the data in `DATA.PSAR`, booted the way the PSP loads it; fails on "game data is missing". |

To check another package version, rebuild the data first:
`make test-data APK=<other.apk> && make test-psp`.

A boot test proves that the build starts, finds its data and walks the
scripted path without a crash or timeout in the emulator. It does not prove
gameplay parity, visual parity, sound, frame rate or memory on real hardware:
PPSSPP hides timing and memory limits of a PSP-1000 (32 MB). Those need a run
on the device.

## Color

`make color-data COLOR_APK=<xapk>`, then `test-color` (host, every stage
loads and plays under ASan, including the x1/x2/x3/Auto cameras and clamps),
`test-psp-color` (`COLOR_BOOT_PASS`; also checks the x1/x2 popup hit
zones, the x2 compact revive/settings/load screenshots and the map/popup
scale save-token round-trip),
`test-psp-color-lang TEST_LANG=ja` (boots with the UI forced to a language
and checks the logged `COLOR_LANG <code>`) and `test-eboot-color`. The fan
translation needs `make color-data-fan COLOR_APK=<xapk>` and
`test-psp-color-fan` (boots with `uk`, checks `COLOR_LANG uk`). See
`docs/COLOR.md`.

## Reporting

Name the targets that were actually run and their result. Say what was not
run, and what needs a look on screen or on the device.
