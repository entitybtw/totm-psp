# Sources and licensing

Who made what, and which licence covers which part of this repository.

## The project itself

The engine (`src/`) and the builder (`builder/`) are original work by the
maintainer, released under **GPL-3.0** (`LICENSE`). The port is GPL-3.0 as a
whole because the arcade rules come from GPL-3.0 code (see NumPlay below).

It is a personal, non-commercial fan project: no sales, no advertising, no
accounts. It is not affiliated with or endorsed by the game's publisher.

## The game

The levels, art, fonts, music, sounds and texts belong to their authors and are
**not distributed here**. They are read at build time from the user's own copy
of the game, which the user must already have. The engine and the builder ship
none of it: no package, no key, no extracted file, no data-bearing EBOOT.

Credits: *Tomb of the Mask* and *Tomb of the Mask: Color* by **Playgendary**.

## Behaviour references

These were read to understand how the game behaves. They are not inputs to the
build and none of their content is copied into the repository.

- **The reference project** — *Tomb of the Mask* on Scratch by **JloAu**
  (<https://scratch.mit.edu/projects/996379166>, also on TurboWarp): menus,
  story flow, popup protocol, much of the art the port follows. Its authoring
  tool is never named in code, file names or identifiers (R4); it is "the
  reference project" (`res_*`, `res.pak`).
- **The Unity WebGL builds** (Funox for the first game, pg.io for Color): a
  reference for layouts, popups, transitions and, later, Color's behaviour.
- **NumPlay** by **Mason363** (<https://github.com/Mason363/NumPlay>, GPL-3.0):
  the stage and arcade rules implemented in `src/arcade/`.

## Third-party code

| Component | Used for | Where |
|---|---|---|
| **pspdev / PSPSDK** | Toolchain, `sceGu`, audio, controls, EBOOT packaging | build |
| **stb_vorbis** (Sean Barrett, public domain / MIT) | Ogg Vorbis decoding | `tools/vendor/stb_vorbis.c` |
| **UnityPy** (K0lb3) | Reading Unity assets of the user's package | builder |
| **fmod_toolkit** (K0lb3) + FMOD | Decoding FSB5 sound banks | builder |
| **Pillow**, **NumPy** | Image and sample processing | builder |
| **python-soundfile** (libsndfile), **python-soxr** (libsoxr) | Vorbis encoding, resampling | builder |
| **Rich** | CLI output | builder |
| **PySide6 / Qt for Python** | GUI | builder |
| **PyInstaller** | Stand-alone packages | packaging |
| **PPSSPP** | Development emulator and headless boot test | test |

Each dependency keeps its own licence; see its repository. Vendored code keeps
its original header and licence text.

## Rule

If a change would add third-party game content to Git, to a release, to a test
fixture or to `data/`, it is wrong. Stop and ask the maintainer.
