# Level data across game versions

Tooling (next.md item D):

- `python -m totm_builder il2cpp-enums <apk|xapk|global-metadata.dat> [Enum]` reads an
  enum's constants from package metadata v24..v31 (fields found by name, size
  by blob stride, end by the type definition's field_count).
- `python -m totm_builder manifest <apk|xapk>` reads package / versionName /
  versionCode from the binary AndroidManifest.xml (base APK of an XAPK).
- `python -m totm_builder levels <apk|xapk> [dir]` (also
  `extract --levels`) finds the level blob (by name `stages` /
  `levels`, else the TextAsset that parses completely into the most grids),
  reads that version's `LevelTileType`, remaps values by name onto the
  runtime's numbering (1.15.1, `CANON`), and writes
  `data/level-versions/<package>-<version>.json` with the enum, the remap,
  per-value cell / level counts, unknown values and values the runtime has
  no support for.
- `totm/extract.py` builds the pak through the same code: no hard 550-level
  requirement any more (a warning), remap applied before packing.

## Versions on disk (2026-11-30)

| Package | Version | Metadata | Blob | Levels | Largest | Remap | Unknown values |
|---|---|---|---|---|---|---|---|
| com.playgendary.tom | 1.15.1 (118) | v27 | stages | 550 | 64x81 / 4200 cells | none | 17 (77 cells, stage 99), 163 (7, stage 190), 229 (1, stage 123) |
| com.playgendary.tombpaint (Color) | 1.10.57 (95) | v31 | levels | 348 | 13x14 / 169 cells | none | none |

`LevelTileType` is a byte enum in both. Color's enum is 1.15.1's minus
Scull, ColorTile, WallSwitcher/On/Off and the localisation tail; every shared
name has the same value, so no remap is needed for these two. Values the
runtime has no behaviour or art for: Scull (20), ColorTile (32) - neither
occurs in the 1.15.1 stages; ColorTile is the bot event's floor (`event_1`).

The values 17 / 163 / 229 are not in 1.15.1's own enum. From the 1.15.1
package notes:
`LevelLoader.AddOthersTiles` (0xbf5dc0) switches on the raw cell byte; for
17, 163 and 229 every branch ends at `prefab = null` (0xbf63e4) and the
`if (prefab)` test (0xbf6bcc) skips the cell, so nothing is spawned.
`IsTileWall` (0xbf3458 / 0xbf44b0) is true only for 3, 5, 8, 98, 114.
`ProcessPointsAndCoins` (0xbf1c04) touches only 19 and 31. So the original
leaves plain empty floor there. The runtime keeps the values in the grid;
they are not solid, not collected and drawn as nothing - the same result.
(The older pak below had 0 / 19 / 85 in those cells: 163 = 19 + 144 and
229 = 85 + 144, likely an editor slip that another release fixed. 1.15.1
itself plays them as empty.)

## The earlier pak was NOT the 1.15.1 level data (replaced 2026-11-30)

The pak used until 2026-11-30 (1,631,772 bytes, 2026-11-28 22:34; copies
`build/obsolete-tests/game.pak.bak` and
`build/obsolete-tests/TombOfTheMask.before-apklevels/`) differs from what `totm/extract.py`
makes from the 1.15.1 APK only in its level block: atlas, sprites,
UI and font are byte-identical (the header differs only in the font offsets after the levels), and it has 550 levels, but 122 of them differ
from 1.15.1 (95 have another width/height, e.g. stage 3 25x17 vs 24x17,
stage 15 28x26 vs 30x30; stage 1 differs in 128 cells; 492,950 cells vs
491,005). In it, stage 99 has empty cells where 1.15.1 has value 17 and
stage 190 has coins where 1.15.1 has 163.

The 1.15.1 APK blob is byte-identical to the WebGL build's `stages`
(`data/webgl-stages.bin`). NumPlay's 200 stages (web caches) differ again
(stage 1 20x35). Where the pak's levels came from is not recorded (an older
or newer mobile version, or the Switch update whose `stages` changed -
`research/switch-packages.md` - are candidates; not verified). The 2026-11-29
audit note "the 550 in the pak are the complete story campaign" checked the
APK blob, not the pak against it.

Since 2026-11-30 (maintainer: levels exactly from the APK) the build embeds
the 1.15.1 levels: `build/TombOfTheMask/game.pak` (1,631,658 bytes) made by
`PYTHONPATH=builder .venv/bin/python -m totm_builder extract <tom.apk> build`.
`PYTHONPATH=builder .venv/bin/python tools/check_pak_levels.py build/TombOfTheMask/game.pak <tom.apk>`
decodes the pak and compares every level with the APK's `stages`
(IDENTICAL, 550/550). The same day totm/extract.py (then totm_extract.py) was fixed: it wrote the
level stream twice (the index pointed at the second copy), 305 KB wasted.

