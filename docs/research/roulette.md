# The original's chest wheel (PopupRoulette)

Source: the Android APK (`com.playgendary.tom_1.15.1-118`, Unity 2020.3.26f1).
Layout and strings come from the `PopupRoulette` prefab and the package's text
data; `builder/totm_builder/totm/roulette_art.py` builds the art;
`src/totm/app_roulette.c` draws and runs it.

## Canvas

`CanvasScaler`: scale with screen size, reference 160 x 284, match height.
All art is one texel per canvas unit (Fortune_piece: 8). The PSP draws the
popup in canvas units at the chosen integer size: x1 (original release layout,
the default) or compact x2 (pixel-exact 2x layouts fitting the 480 x 272
screen: chest 160 x 132 logical units doubled with the buttons in one row,
wheel radius 56 logical units with the arrow above at y 56, reward banner
114 x 92 logical units doubled) and centres it.

## Prefab (positions in units, y up, from the popup's centre)

- ScreenMask: RouletteController never calls ScreenMaskController (WebGL reference),
  so it keeps the prefab state: black Image alpha 0, MaskAnimation stripes
  alpha 1 - moving glitch lines over the home screen, no dimming.
- BlockHeader at (4, -10) from the top-left: Coin_icon (yellow) + black plate
  with the count. BlockSkipits (online feature) not drawn.
- contentChest (x -150, i.e. one phone screen to the left):
  img_background Pop_up sliced (border 2) 114 x 178 at (0, -2), yellow;
  line_header Line_for_settings 100 x 1 at y 70 with a yellow label plate,
  "CHEST"; imgChest Chest_big 54 x 52 at (0, 32); lbl_description at (0, -10)
  ("YOU HAVE\n{0} FREE CHEST" / "NEXT FREE CHEST IN\n{0}"); btnOpen 92 x 26,
  bottom at -54, white Button (sliced, border 10), "OPEN" / "OPEN @{0}";
  btnClose 60 x 23, bottom at -83, yellow, "CANCEL".
- contentWheel (x 0): Wheel 136 x 136; Sector_0..7 Fortune_piece 48 x 68,
  pivot bottom-left, (mirror, angle) = (y,0) (n,90) (y,90) (n,180) (y,180)
  (n,-90) (y,-90) (n,0), all yellow; SectorContent_i at 22.5 + 45 i degrees,
  content hanging from radius 60 (SectorPrize Wheel_prize 18 x 18,
  SectorMask, SectorLabel "@100", SectorEnergy, SectorSkipit); Center Middle
  58 x 58; ArrowContaner at y 78, Arrow 7 x 16 at (0.15, -6).
- contentReward (x +150): Pop_up_new_level sliced (L,B,R,T = 0,30,0,2)
  114 x 104 at (0, 35) (a ribbon pointing down); "YOU WON"; prize_container
  at (0, 36), scale 2 (label "@n", shield "^|n", box, mask); btnDouble (video,
  not on PSP); btnClaim 60 x 23 at -83, "CLAIM".
- Home: ScreenMain/BlockOffers/BtnPlayRouletteFull: cyan (0, 1, 0.82) Pop_up
  plate, black Chest_small, "OPEN CHEST", white Circle badge "1".

Strings from `Language.en` (TextAsset). Font hm_pxl_01-Regular: a bitmap
font, 8 texels per font pixel, rows upside down, "flipped" glyphs turned a
quarter; '@' coin, '^' shield, '#' skipit, '|' a 1 px space.

## Behaviour

- Controller: RouletteController (methods 74950.., ShowContentChest
  0xb439b4, ShowContentRoulette 0xb43d38, ShowContentReward 0xb43fec,
  FixedUpdate 0xb41cb8, ProcessPrize 0xb421c0). The show methods bounce the
  elements by a small amount with 0.06 s DOTween steps; the exact sequence
  was not recorded. PSP: the panels slide in/out (0.3 s ease out), one at a
  time, as their x = -150 / 0 / +150 (a phone screen apart) suggests.
  Assumption, not verified against a running original.
- Spin: NumPlay's SpinWheel/FixedUpdate port (arcade/progress.c).
- Wheel contents: NumPlay's RouletteContent order (25, 200, 25, box, 25,
  250, 25, shield) - the APK's own table was not recorded.
- Box: APK weights (economy-notes.md): masks still locked / coins 25 x
  8..12 (7) / shield (4); energy (2) and skipit (1) are online features with
  no PSP counterpart and are left out.
- Sounds: the controller names Wheel_start, Wheel_stop, Wheel (pip), Unlock
  (fields +164/+168/+172/+176, WebGL reference). SpinWheel: Wheel_start.
  FixedUpdate (55462): the arrow rides a peg (overlap 0..8 degrees, x 5),
  else falls back at 600 deg/s; Wheel at pitch Random.Range(1, 1.04) when a
  forward-turning wheel lets the arrow go (not at the roll-back).
  AnimateSector: Wheel_stop, ProcessPrize, HideContent(2, 1.0): +1.0 s old
  content out, +0.34 s ShowContentReward; its Sequence reaches AnimateReward
  (Unlock for EVERY prize; Roulette_win is not used) after 0.06 + 0.19 + 0.1 s
  (first AppendInterval is a variable, assumed 0). DoublePrize: Unlock.
  The WebGL bundle has no UI clips; the APK clips of the same names are used.
  They are FMOD FSB5 Vorbis in the APK's resource file; UnityPy's FMOD
  decode fails (FORMAT) and no FSB5 decoder is installed, so the PSP uses
  reference sounds (Teleporter, DotPick per peg, StarPick, Star3, Buy).

## WebGL build (build/webgl-ref, 2026-11-29)

From the WebGL reference's table and state values recorded during research:
- PopupRoulette RectTransforms are the same as the APK prefab above.
- `DataManager`: spinMax 1, spinCost 200, spinCooldown 14400 s. get_freeSpins:
  freeSpins <= 0 and now - freeSpinTimestamp >= 14400 -> freeSpins =
  clamp(freeSpins + el / 14400, 0, 1), timestamp += whole cooldowns;
  set_freeSpins(0) from 1 stamps now. Real time (unix timestamp). The PSP
  keeps `chestfree`/`cheststamp` in its progress save (older `chestwait` saves
  are converted), writes the save when the free chest is used and when the
  cooldown ends, and wraps the countdown text in the narrow chest box for the
  longer translations.
- `RouletteContent(epic=false)`: (Coins 1)(Coins 8)(Coins 1)(Prize box)
  (Coins 1)(Coins 10)(Coins 1)(Shield 1), coins x rouletteMoneyBaseValue 25
  = NumPlay's order (now verified). Epic: Coins 150, Skipit 3, Energy 5,
  Shield 10, Coins 100, Skipit 5, Energy 3, Mask (or Shield 15).
- rouletteBoxChances [-, mask (dynamic), 7, 4, 2, 1], box coins 25 x 8..12,
  rouletteWinChances: 100 on the first play, 50 on the second, then 0.
- `UpdateBtnOpenContent`: !tutorialComplete -> Tutorial (free); freeSpins >= 1
  -> Free, "OPEN" (str.btn.open); else Coins, "OPEN @{0}" (str.btn.openCoins)
  with 200. Video never enabled.
- `BtnOpenPressed`: Free -> freeSpins - 1; Coins -> ChangeCoinsCountBy(-200):
  ok -> PlayBuySound, else ShowCoinsShop = notEnoughCoinsPopupPrefab
  (PopupNoCoins: "OOPS!" / shop_FistfulOfCoins_0 / "NOT ENOUGH\nCOINS" / OK)
  and the chest stays.
- Home BtnPlayRouletteFull (UpdateBtnRouletteContent): badge only while
  freeSpins > 0, its text = freeSpins.
- Not ported: the tutorial hand (TutorialMask), DOTween show/hide sequences,
  StarsEffect, the coin icon's Animator2d frames (only frame 0 in the bundle).

## Sector blink and reward stars (WebGL, 2026-12-03)

- Sector_0..7: Animator `BlinkGreenYellow` (bool `disabled`, default false
  but SetContentType sets it true on every sector; AnyState -> BlinkReset
  when true). AnimateSector sets `disabled = false` on the stopped sector.
  Clip BlinkGreenYellow, 0.333 s loop, Image colour streamed curves:
  r 1 -> 0 -> 1, g 0.965, b 0 -> 0.824 -> 0, keys at 0, 1/6, 1/3 s with
  Hermite slopes giving a cubic ease in-out.
- PopupRoulette/StarsEffect: StarsEffectController autoStart 0, rate 20,
  colour (1, 0.965, 0), Star_1, Star_2, Star_3 x4; StopEmitter in
  SetContentType, ActivateEmitter in `<ShowContentReward>b__96_1`.
