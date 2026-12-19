# Tomb of the Mask PSP

A native C port of Tomb of the Mask to the PSP (the engine, `src/`) plus a
cross-platform builder (`builder/`, CLI and GUI) that turns the user's own
game files into a complete EBOOT.PBP. Start with **`docs/README.md`**, then
open only the page of the task.

Open work is in `docs/NEXT.md`: a local file of the maintainer, git-ignored and
never committed, but it is the queue of the work and its instructions. Read it
before starting. On "continue" (продолжай / делай / дальше), take its first
open item and work autonomously without routine questions; update it before
stopping with the exact state, checks, remaining work and next action. If it is
missing (a fresh clone), say so instead of inventing a queue. Explicit new
instructions from the maintainer take priority over the queue.

## The project

One maintainer's own copy of a mobile game, rebuilt as a native program so it
can be played on a PSP. Personal and non-commercial: no sales, no ads, no
accounts, no telemetry. It is not a product and there is no plan to publish it
as one. The code in this repository is GPL-3.0 (`LICENSE`).

- `src/` — the engine. Written from scratch in C with `sceGu`; it reimplements
  the game's behaviour and contains no code from the original.
- `builder/` — the builder. A converter: it reads the user's own package at
  build time and packs the result into a personal `EBOOT.PBP`.

This is the BYO-assets model used by other source ports. The `.gitignore` keeps
game packages, keys, extracted art, audio, levels, text and data-bearing EBOOTs
out of the tree and out of releases; `data/` holds only small derived metadata
(numbers, tile enums). Credits are in `README.md` and `docs/SOURCES.md`.

In the work queue, "read the package", "port a screen", "match the original"
and "as in the original" mean: write a reader for the format and new C code
that behaves the same. They never mean adding third-party content to the tree
or to a release; if a task would need that, stop and ask the maintainer.
The technical names `totm` / `totm-color` refer to the two engine targets and
builder modes; the source games are named and credited in `README.md` and
`docs/SOURCES.md`.

## Communication

- Reply in the maintainer's language. Code, comments and project docs in English
  (the READMEs also in the game's languages).
- Report honestly what is implemented, what remains and what was actually tested.
- Work through related tasks and run the checks yourself; do not stop only to
  ask permission for the next step. Never promise background work after stopping.

## Project rules

| # | Rule |
|---|---|
| R1 | Preserve existing work. Never reset, stash, checkout over or delete unfamiliar changes; back up before risky edits. Old work lives in the git-ignored `archive/`. |
| R2 | Commit, push or publish releases only when the maintainer asks. |
| R3 | No game files in Git or in releases: no APK/XAPK/NSP/SB3, keys, extracted art, audio, levels or EBOOTs with data (`.gitignore`). The engine and the builder carry no game content; the builder reads the user's copies. |
| R4 | No name of the reference project's authoring tool in code, file names or identifiers: the project is "the reference project" (`res_*`, `res.pak`). Credits name sources in the READMEs and `docs/SOURCES.md`. |
| R5 | Keep the engine in `src/`, the builder in `builder/`, developer tools in `tools/`, tests in `test/`, docs and research in `docs/`. |
| R6 | Check changes with the host tests and, for engine changes, `PPSSPPHeadless` (`make test-psp`). Record commands and results in `docs/NEXT.md`. A boot test does not prove gameplay or visual parity. |
| R7 | Real PSP checks are needed for timing, memory, rendering races and performance; PPSSPP is not evidence of hardware performance. Mind the PSP-1000's 32 MB. |
| R8 | Verify mappings between the reference project and the Android data before claiming equivalence; record assumptions and unimplemented mechanics. |
| R9 | C names are `snake_case`. CamelCase only for a name that matches the reference (a sprite, script, broadcast or variable name such as `PopUp_Load`, `ChangeDisplayProgress`, `TickLoop`, the `engine.c` port) and for type names (`TotmApp`, `SV`). One- and two-letter file-local helpers (`S`, `RX`) are shorthand, not words. |
| R10 | Sensitive research details and local workflow notes live only in the git-ignored `docs/NEXT.md` and `archive/`; keep tracked files, docs, code comments, identifiers and commit messages neutral (describe the port as original code that reads the user's own package for the reference project). |

## Entry points

- `src/`: the engine. `make engine` -> `build/engine/EBOOT.PBP`.
  `src/platform/` (gfx, audio, music, save/data, system, sfx), `src/common/`
  (draw, ui, lang, mask, pak, res, arcade_view), `src/totm/` (the TotM front
  end; stages run on `src/arcade/`; `engine.c`/`level.c` are the reference
  Engine port, not linked into the EBOOT, exercised by `make test-engine`), `src/arcade/` (shared arcade rules), `src/color/`
  (the Color engine). Includes are relative to `src/` (`"platform/gfx.h"`).
- `builder/totm_builder/`: the builder (`python -m totm_builder`); `builder/packaging/build.sh` makes the release packages.
- `make test`, `make test-builder`, `make test-data` + `make test-psp`: see `docs/TESTING.md`.
- The user's own copies live outside the tree: `ASSETS_DIR` (default
  `~/totm-assets`), resolved by the Makefile before the repository root.
  `tools/isolate_assets.sh` moves stray packages and keys out of the tree.
