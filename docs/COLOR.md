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
  into the data container (`COLOR.DAT` / `DATA.PSAR`); localisation is C5;
- the GUI has two tabs, `TOTM` and `TOTM-COLOR`, each remembering its own
  package, title, folder, images and engine; the CLI takes `--game totm|color`
  and otherwise builds the game the package is;
- the bundled engines are `resources/engine/` and `resources/engine-color/`
  (`builder/packaging/build.sh` copies both);
- builder tests cover detection, the reader and the game selection.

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
