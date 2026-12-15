# Documentation

Start here, then open only the page for the task at hand.

## What this project is

A native C port of a mobile 2D platformer to the Sony PSP, plus a desktop
builder that turns the maintainer's own copy of the game into a complete
`EBOOT.PBP`. It is a personal, non-commercial fan project: no sales, no
advertising, no accounts, no telemetry. The code in this repository is
GPL-3.0; the game itself is not part of it.

The model, in one line: **the engine is original code, the builder is a
converter, and the user supplies the game files.**

- `src/` — the engine: menus, story, arcade, renderer (`sceGu`), audio, saves.
  Written from scratch in C. It reads a data container that the builder made.
- `builder/totm_builder/` — the converter: CLI and Qt GUI. It detects the
  user's package, reads the levels, atlases, audio and text from it, and packs
  them into an `EBOOT.PBP`.

Nothing from the original game is committed or released: no `.apk`/`.xapk`,
no keys, no extracted art, audio or levels, no EBOOT that carries data. The
`.gitignore` enforces this and `tools/isolate_assets.sh` moves stray packages
out of the tree. `data/` holds only small derived metadata (numbers, tile
enums) used by tools and tests.

Because the port is a reimplementation, "porting" a screen means writing
rendering and logic code that behaves the same, and "porting" a level means
writing the reader for the level format as it appears in the user's own file.
Both are new code in this repository. If a change would require committing
third-party content, that change is wrong — stop and ask the maintainer.

## Repository layout

| Path | Contents |
|---|---|
| `src/` | The engines. `make engine` builds `build/engine/EBOOT.PBP`. |
| `src/platform/` | PSP layer: graphics (`sceGu`), audio, music, input, data container. |
| `src/common/` | Shared by both engines: resources, glyph text, languages, UI widgets, mask sprites, the arcade stage view. |
| `src/arcade/` | Shared stage rules (`arcade/game.h`, `tm_game`): world, player, things, the 60 Hz step; economy, masks, missions, wheel (`economy.h`); sound/effect hooks (`hooks.h`). No PSP calls. |
| `src/totm/` | The TotM front end: `main.c`, the `app_*` screens, story and arcade modes; `stage.h` holds the live stage state. `engine.c`/`level.c` (`engine.h`) are the reference Engine port, not linked into the EBOOT, run by `make test-engine`. |
| `src/color/` | The Color engine: `game.h` (its stage rules on top of `arcade/`), HUD, `main.c`. |
| `builder/totm_builder/` | The builder: detection, extraction, packing, CLI, GUI. |
| `builder/packaging/` | Release packaging (AppImage, zip, wheel). |
| `tools/` | Developer tools: probes, code generation, asset isolation. |
| `test/` | Host tests and the PPSSPP headless boot test. |
| `data/` | Small derived metadata only. No game content. |
| `docs/` | This documentation and `docs/research/` notes. |

## Code conventions

- Includes are relative to `src/` (`"arcade/game.h"`); a header in the same
  folder is included by its bare name.
- C names are `snake_case`. CamelCase is kept only for names that match the
  reference (`PopUp_Load`, `ChangeDisplayProgress`, `TickLoop`, the
  `engine.c` port) and for type names. Rule R9 in `AGENTS.md`.

## How a build works

1. The builder scans a folder for the user's package and the reference
   project file used during development.
2. `detect.py` identifies the package and its version.
3. Extraction reads levels, the tile atlas, the glyph font, economy data,
   UI/arcade sprites, sounds and music out of the user's copy.
4. `container.py` / `pbp.py` pack the engine binary and the extracted data
   into an `EBOOT.PBP`.
5. On the PSP the engine reads everything from the EBOOT's `DATA.PSAR`
   (`TOTMDAT1`), or from `TOTM.DAT` next to the ELF in tests.

## Checks

```sh
make engine                 # engine only, no data
make game APK=<pkg>         # complete EBOOT via the builder
make test                   # host tests
make test-builder           # builder unit tests
make test-data              # test data container
make test-psp               # PPSSPP headless boot test (TOTM_BOOT_PASS)
make test-lang TEST_LANG=ru # boot test in another UI language
```

`docs/TESTING.md` explains each target and what a pass does and does not prove.

## Pages

| Page | What it covers |
|---|---|
| `docs/TESTING.md` | The checks, what they prove, and the limits of a boot test. |
| `docs/BUILDER.md` | The builder: CLI, GUI, extraction, packing, packaging. |
| `docs/SOURCES.md` | Credits, third-party code and the licensing of each part. |
| `docs/COLOR.md` | Design of the second game port, on the same engine. |
| `docs/NEXT.md` | The maintainer's live work queue (local, git-ignored). |
| `docs/research/` | Notes on the level format, UI screens, economy, audio. |

## Rules of the road

- Preserve existing work; never reset or delete unfamiliar changes.
- Commit, push or publish only when the maintainer asks.
- Report what was implemented, what remains and what was actually tested.
  A boot test is not proof of gameplay or visual parity.
- Real PSP checks are needed for timing, memory and performance.
