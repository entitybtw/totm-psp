# Project brief for Claude Code

Read this first. It is the stable context. `docs/NEXT.md` is the live queue,
`AGENTS.md` holds the project rules, `README.md` is the human-facing page.

## What this repository is

A from-scratch C engine for the Sony PSP that reimplements the gameplay of a
2D mobile/arcade platformer and renders it with `sceGu`. The repository holds:

- `src/` — the engine (menus, story, arcade, renderer, audio, save);
- `builder/` — a cross-platform CLI + Qt GUI builder that turns the user's own
  resource package into a complete `EBOOT.PBP`;
- `tools/` — developer tools (extraction, code generation, probes);
- `test/` — host tests and the PPSSPP headless boot test;
- `docs/` — developer docs and research notes.

The game's art, audio, level data and text are **not** in this repository.
They are read at build time from files the user supplies (BYO-assets model).
The builder detects the user's own package, extracts what it needs and packs
the result into the EBOOT.

## Asset and licensing posture

Non-commercial fan port, GPL-3.0, BYO assets. The engine is original C; the
builder is a converter that reads the user's own copy. This is one person's
build for their own PSP, not a product: nothing is sold, and the only things
published are the GPL engine and builder, which carry no game content.

Queue items phrased as "port a screen", "match the original" or "as in the
original" mean new C code with the same behaviour plus a reader for the file
format. They never mean copying assets or code into the tree.

- Engine and builder: GPL-3.0 (see `LICENSE`).
- No third-party game content, packages, keys, extracted art/audio/levels or
  data-bearing EBOOTs are committed or released.
- `data/` contains small derived metadata (numbers, tile enums) used by tools
  and tests. It is not game content and must stay that way.
- Never add a game package, a key file or extracted assets to Git, releases,
  tests or fixtures.
- If a task would require shipping or committing third-party content, stop and
  ask the maintainer.

If a change would alter this posture, stop and ask. Do not edit `README*.md` or
`LICENSE` unless the maintainer explicitly asks.

## Build and checks

```sh
make engine                 # build/engine/EBOOT.PBP (engine only, no data)
make game APK=<pkg>         # complete EBOOT via the builder
make test                   # host tests
make test-builder           # builder unit tests
make test-data              # build the test data container
make test-psp               # PPSSPP headless boot test (TOTM_BOOT_PASS)
make test-lang TEST_LANG=ru # boot test with another UI language
```

The user's own packages live outside the repository. `ASSETS_DIR` defaults to
`~/totm-assets`; `APK` is resolved from there first, then from the repository
root.

## Conventions

- Reply to the maintainer in their language; code, comments and docs in
  English.
- Keep the engine in `src/`, the builder in `builder/`, tools in `tools/`,
  tests in `test/`, docs in `docs/`.
- The reference project is "the reference project" (`res_*`, `res.pak`); do
  not put its authoring tool's name in code, file names or identifiers.
- Preserve existing work. Never reset, stash, checkout over or delete
  unfamiliar changes; back up to the git-ignored `archive/` before risky edits.
- Commit, push or publish only when the maintainer asks.
- Report what was implemented, what remains and what was actually tested. A
  boot test does not prove gameplay or visual parity.
