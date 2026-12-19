# Mobile APK versions the extractors read (Q6)

Checked 2026-12-05 with `make test-apk-versions` (test/apk_versions_check.py):
each APK/XAPK in the repo root is re-extracted and must equal its
data/level-versions/ and data/economy/ JSON.

| | com.playgendary.tom 1.15.1 | com.happymagenta.fromcore 1.2.28 |
|---|---|---|
| Unity data | packed `assets/bin/Data/data.unity3d` | loose `assets/bin/Data/*` (level0, sharedassets*.assets.splitN, globalgamemanagers, *.resource) |
| Metadata | v27 | v24 (sub-version 24.1: type record 100 B, method 52 B, global `CodeRegistration.methodPointers[methodIndex]`) |
| Code tables (arm64) | per-image code-gen module | CodeRegistration (methodPointersCount = max methodIndex + 1, unique) |
| Metadata usages | slot -> word `(usage<<29)\|(idx<<1)\|1` | `MetadataRegistration.metadataUsages[dest]` + `metadataUsagePairs` |
| Il2CppGenericClass | `const Il2CppType*` | `TypeDefinitionIndex` |
| Levels | 550 (`stages`) | 300 (`stages`), same tile values, remap 0 |
| LevelTileType | 94 names | 89 names; no Scull 20, ColorTile 32, WallSwitcher 25, WallSwitchOn 26, WallSwitchOff 27 (Star stays 4) |
| Masks | 40; `MaskData.id/disabled/unlockCost/features/color` | 16; `index/indexInShop/name/type/levelToUnlock`, prices from code `DataManager.MaskUnlockCost` = [0,200,500,1000,1000,1000,2000,3000,4000,5000] indexed by mask id (BlockMaskController.UpdateButtonState/BtnPressed pass maskIndex; `id < 10 ? arr[id] : 0`), so ids 10-15 cost 0 coins (not level/coin-unlocked; their `type` decides) |
| Missions | `MissionsSettings` (8) | no `MissionsSettings`; built in code: `DataManager..ctor` fills a string[] with one `"t1:t2:..."` target list per `MissionType` (same 8 types, same targets), `ActiveMissionsInfo` a string[] of rewards `25 50 50 75 75 100 100` per target index; flags (in one run, match value, repeatable) not stored, taken by type name (totm/economy.py MISSION_RULES) |
| Level XP | `DataManager..ctor` i64 array | `DataManager.get_levelTargets` splits the literal `"0 1000 3600 ..."` (same 20 values) |
| Upgrade costs | `DataManager.InitializeData` i32 array | `DataManager..ctor` i32 array (same 9 values) |
| Getter names | `get_revivesCountArcade`, `get_rouletteBoxChanceCoins` | `get_revivesCountStages`, `get_rouletteBoxChanceMoney` |
| Colours | `GameSettings._yellowColor/_greenColor/_freezeColor/_wallColors` | the `GameController` scene object: the same three colours, wall pairs as `mainColors[i]`/`subColors[i]` (13, same values) |
| Art / sound names | `pw_*_big`, `shop_FistfulOfCoins_0`, `music_menu/gameplay/logo` | `*_big`, `FistfulOfCoins`, `Music_music`/`Story_music` (assumed menu / levels), no logo music; no wall switch art, no `ShopTabButton_*`, `score_separator`, `Star_get_2`, `fish_hedgehog_attack_0`, `Roulette_win` |
| Audio | 105 FMOD banks | 79 FMOD banks |
| Full pak | 550 levels, 274 sprites, 228 glyphs (byte-identical to build/TombOfTheMask/game.pak) | 300 levels, 263 sprites, 227 glyphs; check_pak_levels IDENTICAL (not loaded by the PSP runtime yet) |

The builder accepts exactly these two versions (`detect.SUPPORTED`); any
other version of either package is listed by `scan` but not used.  1.26.1
was tried and dropped (renamed UI art, a redesigned title, economy in a
remote config, daily missions).

Absent getters/fields are listed in the economy JSON `missing` key rather
than guessed.  The builder decides the optional features from what the APK
actually has (builder/totm_builder/features.py: missions, levels, wall
switches): an off feature's art is left out of the EBOOT, its tables are
packed neutral and its bit in the "economy" entry is 0, so the engine hides
its button / popup (TM_FEAT_* in src/arcade/game.h).  Sprites and sounds an
APK has under none of their names (assets.py SPRITE_ALIASES / SOUND_ALIASES)
are left out and logged; the engine draws / plays nothing for them.

1.2.28 level data contains values 25 and 27 (one level each) that its own
enum does not name; 16/17/18/163/229 are unnamed in both versions.

Note: next.md called 1.2.28 "the latest", but it is the original
Happymagenta build and OLDER than 1.15.1 (package com.happymagenta.fromcore,
versionCode 29 vs 118, metadata v24 vs v27, 300 vs 550 levels).

Not covered: armeabi-v7a-only APKs (the metadata readers parse the ARM64
libraries), metadata v29+/v31, non-metadata builds and AssetBundle-split
(OBB/PAD) releases.

## 1.2.28 data in the reference-port runtime (checked 2026-12-05)

Built with the 1.15.1 binaries and run against `build/v1.2.28/TombOfTheMask/game.pak`
(extracted by `python -m totm_builder extract tomb-of-the-mask-1-2-28.apk build/v1.2.28`):

- reference-anylevel-test: 300 levels + 2000 random grids, no crash (ASan/UBSan).
- reference-stage-bot: bot cleared 182 of 200 numbered stages, 0 unexpected misses.
- reference-engine-levels-test, reference-stage-tiles: pass; unknown tiles drawn as nothing.
- reference-switch-test: FAIL "no stage with a reachable switcher" - expected, 1.2.28
  has no WallSwitcher/WallSwitchOn/Off in its enum (its single stage with 25/27,
  stage 27, has them as unnamed values).
- PSP boot test (reference-test.elf with the 1.2.28 paks.o/sections.o embedded,
  PPSSPPHeadless): TOTM_BOOT_PASS, log identical to the 1.15.1 run apart from
  SND/PERF timing and HEAP.
- 2026-12-05 (later): the builder makes a complete EBOOT from the 1.2.28 APK
  (features: missions on, levels on, wall_switches off; 10 + 5 sprites and
  Roulette_win / music_logo left out); boot-test.elf with its TOTM.DAT:
  TOTM_BOOT_PASS.  Gameplay and visuals not checked.
- No 1.2.28 stage matches a 1.15.1 stage of the same size (<25% cells
  different), so its unnamed tiles cannot be named by diffing against 1.15.1.

