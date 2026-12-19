# Tomb of the Mask: Color — package format and game structure (C1)

Notes from reading the maintainer's own copies (2026-12-06). No extracted
files are kept in the tree; only facts, counts and names needed to write the
reader and the engine.

## Inputs read

| Copy | Unity | Metadata | Notes |
|---|---|---|---|
| Android XAPK 1.10.57 (`com.playgendary.tombpaint`) | 6000.0.71f1 | v31 | builder input |
| WebGL build (pg.io, built 2023-11-14) | 2021.3.32f1 | v29 | behaviour reference only |

XAPK layout: `com.playgendary.tombpaint.apk` (game data under
`assets/bin/Data/`: `data.unity3d` ~6 MB UnityFS bundle, `sharedassets1.resource`
for audio, `Managed/Metadata/global-metadata.dat`), plus
`config.arm64_v8a.apk` / `config.armeabi_v7a.apk` with the native library.

The WebGL `Desktop.data.unityweb` is gzip → `UnityWebData1.0` (header: u32
header size, then {u32 offset, u32 size, u32 name length, name} records),
holding its own `data.unity3d` and `global-metadata.dat`.

## Levels

- 348 TextAssets named `L.S` (L = 1..116, S = 1..3): one level = three
  stages. They are Tiled TMX maps (orientation orthogonal, 96 px tiles, one
  tile layer, a 144-tile tileset `tiles` whose per-tile property `ID` is the
  `LevelTileType` value). Map sizes 8..12 × 8..14.
- TextAsset `levels` (39 847 bytes) is the compiled form the game reads: 348
  records in order 1.1, 1.2, …, 116.3, each `u8 0, u8 width, u8 height,
  width*height × u8 LevelTileType`, row-major, top row first. Sum checks
  exactly (348×3 + 38 803 cells). `StageInfo` = {width, height, tiles,
  lavaSpeed, lvlName}; the first header byte is 0 in every record and matches
  `lavaSpeed`.
- The builder reads `levels` only; the TMX copies and `_max` are not needed.
- WebGL vs XAPK `levels`: identical except two stages (indices 166 and 190,
  i.e. 56.2 and 64.2) where the XAPK replaced a cell with `TimerWall` (121).

### Tile types used by the 348 stages

`LevelTileType` is the same enum as TotM (89 constants; values identical to
`docs/research/level-tile-types.md`). Color uses a subset:

| Value | Name | Cells | First stage |
|---|---|---|---|
| 1 | Enter (player start) | 346 | 1.1 (one per stage; 2 stages have none) |
| 3 | Wall | 20 833 | 1.1 |
| 19 | Coin — the paintable floor cell | 16 020 | 1.1 |
| 0 | None | 2 | 34.1 |
| 8 | Spikes | 3 | 6.2 |
| 98 | MSpikes | 682 | 4.3 |
| 56/57/68/69 | Tramplin DR/DL/UR/UL | 110 | 1.3 |
| 73/74/85/97 | Cannon L/R/U/D | 139 | 2.3 |
| 102 | Fish | 43 | 13.1 |
| 121 | TimerWall | 128 | 15.2 |
| 49–55 | PortalH1..7 | 56 | 11.1 |
| 61–67 | PortalV1..7 (no V6) | 46 | 17.3 |
| 76/77/88/89 | Bat R/L/U/D | 72 | 17.1 |
| 13–15 | MonkeysTrigger1..3 | 19 | 51.2 |
| 80–82, 92–94 | SnakeEnter/Exit/Trigger 1–2 | 304 | 51.1 |

Not used: Exit, Star, Dot, Ice, BonusDoor, ZoneExit, platforms, LightBall*,
Teeth, Rotation, powerups. There is no exit tile: a stage ends when the floor
is painted (see Behaviour, to confirm in code).

## Code (Assembly-CSharp, 420 types)

Player start (`LevelLoader.AddTiles` 0x1cbe658, `TileIsOkForEnter`
0x1cbe258, read 2026-12-12): rows are scanned from the bottom; the start is
the first Enter, else the first Coin, whose cell has a wall directly above.
21 stages start away from the authored Enter this way (two have none).

Object placement (`LevelLoader.AddOthersTiles` 0x1cc1a7c, read 2026-12-12):
every object comes from `GameObjectsPool` and is put at the same spot,
`(origin.x + cell * x, origin.y + cell * row, 0)` (fields +0x11c/+0x120/+0x118),
so no object type has its own offset. Per type only the prefab and its
direction field differ: trampolines 56/57/68/69 (+0x90 = DR/DL/UR/UL vector),
cannons 73/74/85/97 (direction byte; also offered to `RotorController.AddTile`
when the cell is in a rotor zone, none in Color), bats 76/77/88/89 (+0xa4
direction; the cell then becomes Dot 31 and is read again), fish 102, timer
wall 121. Trampolines, timer walls, coins and bats add to `stageDotsAll`, as
`paintable()` in `src/color/game.c` already has. The `InvertSectionLines`
step of `ProcessTiles` never runs in Color: its only caller
(`GameController.GenerateStage`) passes zero flags.

Same studio codebase as TotM: `GameController`, `LevelLoader`,
`PlayerController`, `GameObjectsPool`, and controllers for every object
(`CannonController`, `BatController`, `FishController`, `SnakeController`,
`MonkeyController`, `TimerWallController`, `PortalController`,
`TramplinController`, `MSpikesController`, `SpikesController`, …).

Color-specific parts:

- `PlayerController`: brush painting (`StartNewBrush`, `FinishCurrentBrush`,
  `UpdateBrushesColor`, `brushPrefab`), trail, colour blink; still slides
  wall to wall (`JumpWithDirection`, `moveSpeed`, `runSpeed`).
- `GameController`: colour palettes (`mainColors[]`, `subColors[]`,
  `_activeColorPair`, `blendTextures`), animated dot/wall/MSpikes colours,
  `levelIndex` + `stageIndex`, cannon/fish shot cycles, revive.
- `GameStateController`: one-screen flow — logo, `LEVEL n` label, three stage
  indicators (`StageIndicatorsController`), "swipe to play" tutorial hands,
  level-complete block (`LevelCompletedBlockController`, random congrats text),
  "tap to next", skip-level, revive popup (`PopupReviveController`, coins or
  ad), shop popup, settings popup.
- `MaskData` list in `GameSettings`: masks with idle/arrive/jump/long-jump/run
  sprite sets and a jump sound (the audio has 17 `Mask*` jump clips).
- Remaining classes are SDK/ads/IAP/subscription/analytics — not ported.

No localisation tables were found among the TextAssets; UI strings appear to
be English, set on UI prefabs (to confirm when reading UI objects).

## Art and audio

- Sprite atlases: `UI` (1024×512), `game_tiles` (128×128), `game_objects`
  (512×128), `game_effects` (512×256), `game_chars` (512×512); plus
  `bg_element_0..12`, logos.
- 48 AudioClips: `Story_music`, `Coin`, `Death`, `Landing`, `Portal`,
  `Tramplin`, `Cannon`, `Bat`, `Snake_*`, `Monkey_*`, `Revive`, `Button`,
  `PopUp`, `Buy`, `Logo`, 17 × `Mask*`, …

## Win test (Android build notes, 2026-12-06)

- `LevelLoader.ProcessPointsAndCoins` (0x1cbef34): every `Coin`(19) and
  `Dot`(31) cell index goes into a list and becomes `Dot`; then
  `n = Random.Range(coinsMin, coinsMax + 1)` (`DataManager.get_coinsMin`
  = 3, `get_coinsMax` = 5, both constant getters, so 3..5), capped at the
  list size, and `n` random list cells are turned back into `Coin` (swap-remove, no
  repeats).
- `LevelLoader.AddOthersTiles` / `AddPortals` increment
  `DataManager.stageDotsAll` once per paintable cell: `Coin`(19),
  `Dot`(31), the four trampolines (56, 57, 68, 69), `TimerWall`(121) and
  each portal. So trampolines, timer walls and portals must be painted too.
- `PlayerController.ProcessCollider` (dispatch on GameObject tag) increments
  `stageDotsCollected` on first touch and calls
  `GameController.CheckIfLevelCompleted` (0x1cbc9cc): when its "check" flag
  is set and `stageDotsAll == stageDotsCollected`, it clears the flag,
  stops input and calls `GameStateController.CompleteLevel(0)`. A stage is
  won by painting every counted cell; there is no exit tile.

## Speed and palettes (recorded 2026-12-06)

- `DataManager.get_playerSpeed` returns the constant 5.0 (units a second),
  as do `get_reviveTimeout`, `get_powerupCooldown` and
  `get_powerupCooldownVar`. The TotM engine's dash step (25600/9 of TT=4096
  per 0.12 units, 60 steps a second) is exactly 5.0 units a second, so
  `src/arcade/player.c` movement carries over unchanged: the Color tile is
  also 0.12 units (`DataManager.tileSize`, set in `DataManager..cctor`,
  copied to `LevelLoader.tileSize` in `AddTiles`).
- `GameController` (scene MonoBehaviour, read from the package's
  serialized fields with `builder/totm_builder/il2cpp/serial.py`, which
  handles metadata v29/v31
  `attributeData` since this session): `mainColors[13]` and `subColors[13]`
  RGBA float pairs, plus `blendTextures[13]` / `blendTexturesSmall[13]`
  sprites (one per palette), `_yellowColor` (1, .965, 0), `_greenColor`
  (0, 1, .824), `_freezeColor` (.729 grey). `PlayerController.mainColor` is
  the same yellow.

## Palette choice, timers, revive (notes from 2026-12-06)

- `GameController.InitWithLevelIndex`: palette `i = activeLevel %
  mainColors.Length` (13). `_activeColorPair = (mainColors[i],
  subColors[i])`; `wallColor` and `traceColor` both take `mainColors[i]`;
  `HardLightMaskController.SetPattern(i, main, sub, blendTextures[i],
  blendTexturesSmall[i])`. The wall sprite set is `activeLevel %
  LevelLoader.wallTypesCount` (length of the serialized array at
  `LevelLoader+0x20`, `wallPrefab`: 6 prefabs). The stage index does not change
  the palette.
- `GameController..ctor`: `shotCicleCannons` 1.1 s, `shotCicleFishes`
  2.1 s, `rotorCicle` 2.1 s.
- Revive and economy defaults live in `HMRemoteConfigValues..ctor` (remote
  config, these are the offline defaults): `revive_cost` 50 coins,
  `coins_for_video` 50, IAP coin packs 250 / 500 / 900,
  `free_level_skips_count` 1, `free_revives_count_for_premium` 5. Field
  offsets come from the type's `fieldOffsets` entry; the routine has no
  per-field const table, so `il2cpp/consts.py` reports `?` for it.
- `DataManager.get_coinChance` 0.05, `get_bonusCoinChance` 0.30.

## Death and the revive popup (1.10.57 notes, 2026-12-08)

- `GameController.ProcessPlayerDeath` shakes the game
  (`ShakeGameWithRotation`, 4.0), sets `stageFailed` / `loseReason`, then
  tail-calls `MonoBehaviour.Invoke(<literal>, 2.0)`. The literal is not
  resolved; `ShowSaveDialog` is the only death-to-popup method, so the popup
  opens 2 s after the death.
- `PopupReviveController.Initialize` sets the time total and the time left
  (`+0xb8`, `+0xbc`) to `reviveTimeout` (5 s). `Update`, while no popup is
  above and no full-screen ad shows, subtracts the frame time; at 0 it calls a
  virtual method (the close path, which one is not resolved) and otherwise
  sets the progress bar's `fillAmount` to left / total.
- `ReviveCanvas/content/timeBar`: a 132 x 146 `Radial_bar` (12 px sliced,
  border 5: a rounded outline 2 units thick) with a `Mask`
  (`m_ShowMaskGraphic` false) over `progressbar`, a `pixel` Image of type
  Filled, `m_FillMethod` 4 (Radial360), `m_FillOrigin` 2 (top),
  `m_FillClockwise` 0. Seen: a yellow frame round the popup that drains
  counter-clockwise from the top over 5 s.
- Masks: `GameSettings._masksDataList` holds 14 `MaskData` (sprites and jump
  audio only). There are no mask prices or unlocks:
  `DataManager.get_activeMaskInfo` returns `masks[0]` unless
  `premiumModeEnabled` (subscription), then `masks[activeLevel % 14]`.
  `get_newMasksReward` = 13 is only shown in the subscription feature list.
  `PopupShopController` sells coin packs, no-ads and the subscription only.
- No revive limit (read 2026-12-12): `GameController.ShowSaveDialog` calls
  `GameStateController.ShowSaveDialog` on every death (unless the stage's dots
  are all collected, then `CompleteLevel`), which opens the popup without a
  check. `PopupReviveController.BtnContinueCoinsPressed` calls
  `DataManager.ChangeCoinsCountBy(-cost)` (cost: remote config `+0x90`); on
  success it bumps `revivesLevelSoft` / `revivesStageSoft` (statistics only,
  read back by `CompleteLevel` / `ResetActiveStageWithReason`) and calls
  `ProcessGameSaving(1)`; on failure it opens the shop or an offer (dropped).
  So `COLOR_REVIVES` is 255, the cap of the shared uint8 counter.

## The revive popup's animation (1.10.57 notes, 2026-12-12)

`PopupReviveController` fields from 0x28: progressBar, lblCoinsValue, image,
timeBar, btnContinue, btnCoins, btnCoinsText, coinsBlock (0x60),
headerTransform, btnContinueVideoTransform, btnContinueCoinsTransform,
btnCloseTransform (0x80), the three sprite lists, the three clips, _saveTimeout
(0xb8), _saveTime, _saveGameActivated, _rect (0xc4, the popup's rect; width at
0xcc). `HM.Easing` is {ease byte, graph byte, rate float};
`Animator2D.ProgressFactorWithTime` with graph 0: ease 1 = 1 - (1 - t)^rate,
ease 2 = t^rate, 0 linear. Every tween below has rate 2.

- `Initialize` plays popupAudio (PopUp) and starts, all at once:
  image `SetScale(100, 0.1, 1)`, `ScaleTo(0.9, 0.1)` 0.2 s ease 1,
  `ScaleTo(Vector3.one)` 0.1 s linear, then `ActivateImage` (the idle
  Revive_pop frames at 12 fps); `AnimateTransformFrom` for coinsBlock
  (Vector2.left, its action `ActivateTimer`), lblRevive (right), the video
  button (left; not ported), the coin button (right), btnClose (left).
- `AnimateTransformFrom(rt, v)`: `AddPosition(v * width)`, `MoveBy(-v *
  (width + 5))` 0.2 s ease 1, the action, `MoveTo` the anchored position
  0.1 s linear. So the timer starts 0.3 s after the popup opens.
- `Update`: only while timeBar is active, `_saveTime -= dt`, fill =
  `_saveTime / _saveTimeout`; at 0 it calls the vtable slot 0x188 (by layout
  `BtnClosePressed`), i.e. `ProcessGameSaving(false)` with its exitAudio.
- `ProcessGameSaving(saved)`: timeBar off, `AnimateClosing`, the image's
  `SpriteAnimationController.ResetAnimationWithFrames(happy or sad,
  ClosePopup)`, saveAudio (Rescue_yes) or exitAudio (Rescue_no).
- `AnimateClosing` -> `AnimateTransformTo(rt, v)` with the same directions:
  `MoveBy(-5 v)` 0.1 s linear, `MoveBy(v * width)` 0.3 s ease 2. The image
  is not moved or scaled.
- `SpriteAnimationController.Update` calls the complete action once the last
  frame has had its 1/12 s: Revive_1..8 ends at 8/12 s, Give_up_1..12 at 1 s.
  `ClosePopup` raises OnPopupReviveClosed(saved) and `PopupController.
  BtnClosePressed` destroys the popup at once (no sound, no fade of the mask).

## Not ported: ads, purchases, subscription (decided 2026-12-06)

Cut outright, never stubbed: these exist only to show ads or sell.

- Ad flows in `GameStateController` (`*AfterAd`, `*AfterInterstitial`,
  `ShowInter*`, `ProcessPopupsAndBanner*`, `RewardReceived`),
  `CanvasAdsController` (`banner_top`/`banner_bottom`, `fullscreen`,
  `btn_banner_close*`).
- Revive by video (`ReviveCanvas/btnContinueVideo`); revive for coins stays.
- Skip level (`GameCanvas/btnSkipLevel`, icon `Video_small`): a rewarded
  video button; not ported.
- Shop (`ShopCanvas`: coin packs, no-ads, subscription; `btnShop`,
  `Shop_button`), `OfferCanvas`, `btnCollectVideo` / `btnCollectInstagram`
  (`icon_coin_x2`, `Chest_big`, `icon_insta`), every `Subscription` page and
  popup (`sbscr_*`, `sub_ill_*`), restore purchases, premium mode.
- Phone-only: rate us, notifications, vibration, consent/privacy buttons.

`builder/totm_builder/color/extract.py` (`AD_SPRITES`, `AD_PREFIXES`,
`PHONE_SPRITES`) keeps that art out of the data container. With premium cut,
the player wears mask 0; the other 15 MaskData sets are still packed for a
possible offline mask option (C4/C5 decision).

## Builder reader (C2, 2026-12-06)

`builder/totm_builder/color/extract.py`, `make color-data` ->
`build/color/COLOR.DAT` (TOTMDAT1, ~3.4 MiB): `levels` (checked record walk),
`palettes` (`CPAL`), `masks` (`CMSK`), `res.pak` (895 sprites, white/black
art only, 3 pages), `sfx` (46 clips), `music_game.ogg`, `music_logo.ogg`,
`font` (`CFNT`, the package font plus CJK/Ukrainian glyphs), `ui` (`CUI3`
English labels/congrats) and `tables` (`TBL2`: the port's UI strings for the
ten locales and optional fan `uk`, plus the splash logos). `detect.py` knows
the package (game `color`); `totm-builder build` refuses it until the Color
engine exists.

## Open

Nothing blocking C3/C4. Port decision for C4/C5 (maintainer): mask 0 always,
or the former premium per-level rotation as a plain option (not a purchase).
