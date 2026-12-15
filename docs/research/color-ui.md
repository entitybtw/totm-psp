# Color UI — screens, layout and animation timings

Sources: the user's Color XAPK 1.10.57 (`com.playgendary.tombpaint`): scene
canvases dumped with `tools/color_ui_dump.py` (RectTransforms and serialized
MonoBehaviour fields through the IL2CPP metadata), controller timings read
statically from the arm64 `libil2cpp.so`. The WebGL build was a layout
reference only. method entries were not recorded when this was read; the
values below are the ones `src/color/hud.c` and `src/color/main.c` use, with
the controller each comes from. Nothing here was checked on hardware.

Reference canvas: 160 x 284 units, portrait. The PSP screen is landscape, so
the canvas's columns are placed left and right of the stage, anchors and
sizes copied 1:1 at about 0.96 px a unit (`src/color/hud.c`).

## SplashScreen (start scene)

- Background black; `content` is a CanvasGroup with LogoPG (top 430 units over
  the centre) and LogoHM (top 20 under it) on a 1370 x 2436 canvas.
- The builder draws both at their PSP size in full colour
  (`assets.splash_images`, shared with TotM; packed in the `tables` entry).
  TotM's SplashScreen has a third element Color lacks: LogoShelzy (anchor
  bottom centre, top 420 units up, 300 x 196, a gradient `Shelzy` sprite).
  The Color 1.10.57 XAPK has no Shelzy sprite, texture or string at all
  (checked 2026-12-11: every split, bundle and global-metadata).
- FadeOutAndStartGame: alpha -0.03 a step over 0.3 s.
- The port holds the splash 1.5 s (`HUD_SPLASH_HOLD`) in place of the scene
  load. Nothing answers input while it shows.

## Game logo (GameLogoController, ProcessFirsRun)

- imgLogo plays Logo_reveal_1..13 at 20 fps (SpriteAnimationController);
  170 x 70 units, pivot bottom, 20 units under the line.
- At frame 13 (0.65 s): popupSound `PopUp`; ShowSeparatorAndSubName: imgLine
  (Line_for_settings, sliced, 108 x 1) from its width to the left and lblLogo
  "COLOR" (size 16, white) from its width to the right, each MoveToX -+10 over
  0.2 s (ease in) then 0 over 0.1 s.
- gameLogoAudio `Logo` = music_logo.ogg (2 s), then music_game.ogg.
- HideAnimated (first move, ActivateStage): all three FadeTo 0 over 0.2 s.
- ICON0 (`color.icon`) is this block as the game leaves it, on black.

## Level label and stage dots (GameCanvas content)

- lblLevel "LEVEL" + the port's number; three 12-unit dots, spacing 3,
  33 units down; Notif_on up to `index`, Notif_off after; colour
  GameController.wallColor0.
- Hidden under the game logo; ActivateStage drops them from 100 units up
  (MoveBy, 0.2 s).
- AnimateLastIndicator: the last lit dot ScaleTo 1.2 over 0.01 s, then 1 over
  0.2 s. set_index on CompleteLevel lights the third dot.
- lblSwipeToPlay: bottom band, blinking; FadeTo 0 over 0.1 s on the first move.

## Port layout (scaling)

The reference canvas is portrait, so the port uses the landscape screen:
the level label keeps the package's size 16 at row 10, the three dots are
drawn at x1 (12 px) at row 24 with 15 px spacing, and the HUD strip ends at
row 32 (`HUD_LABEL_Y`, `HUD_DOTS_Y`, `HUD_BOTTOM` in `src/color/hud.h`).
The stage viewport is rows 32..272 (240 px). Stages draw at the 24 px cell
(map size 2, pixel-exact); up to 10 rows fit whole and are centred, taller
stages follow the player vertically between the stage edges. The HUD mask
covers only the top strip.

## Localization and popups

The port's own UI text (labels, prompts, congrats, settings/credits/load/save
popups) comes from `color_strings.json` through `src/common/lang.c`; the
package's English `CUI3` labels and congrats remain fallbacks, and the logo
"COLOR" is not translated. The settings popup is 228 x 152: load / save /
reset are 64-wide buttons centred at dx -70/0/70 (fits German
`ZURÜCKSETZEN`), then music / sound / fps, credits (90 wide) and language
(140 wide, showing `lang_name`). Text popups are 220 wide (inner 206 px;
fits the longest translations) with heights unchanged (credits 108, load 84,
saved 46). CJK glyphs are half-scaled at size 16 in `gfx_text`, as in TotM.
The language button cycles the available languages and writes the choice
with the other settings.

## BlinkController (TAP TO NEXT, SWIPE TO PLAY)

- _colors yellow 0xf7ff00 and purple 0xd600fa, _frequency 1: the colour runs
  linearly from one to the other over a period, then back.

## Screen overlay (GameStateController.screenOverlay, OverlayMaskController)

- ProcessNewLevel(WithInter): fades in over 0.4 s, then the stage is built.
- RunNewLevel: plays `Fade_zoom` (PlayFadeSound), waits 0.1 s, fades out over
  0.6 s.
- The overlay is a black Image at the faded opacity with ScreenMask rows over
  it (2-unit rows, every other one opaque), swapped with ScreenMaskInvert every
  0.1 s.

## Level completed (AnimateLevelComplete, LevelCompletedBlockController)

- Every stage, not only the third: CheckIfLevelCompleted (0x1cbc9cc) calls
  CompleteLevel(0) and AnimateLevelComplete with no stage test, and
  CompleteLevel calls AnimateWithSuccess(true) unconditionally (0x1cd8c74);
  AnimateLevelComplete ends in ShowInterAndActivateBtnTapToNext, so every
  stage waits for TAP TO NEXT.
- The stars start at once; the game overlay's mask rows FadeTo 1 over 0.4 s
  after a 1 s wait.
- AnimateWithSuccess: a random entry of `textsCongrats` (read by the builder,
  `ui` entry CUI2); imgLine scale x 0 -> 1 over 0.2 s (ease in) after 0.2 s;
  lblCompleted from the left, lblCongrats from the right, each after 0.2 s
  MoveToX -+10 (0.2 s, ease in) then 0 (0.1 s). popupSound after the 0.2 s
  delay.
- ActivateBtnTapToNext at 1.4 s (`HUD_TAP_AT`): TAP TO NEXT FadeTo 1 over
  0.1 s, blinking; the button works from then on.
- PlayerController.exitAudio on the win: `Roulette_win`.

## Revive popup (ReviveCanvas, PopupReviveController)

- overlay: an Image black at alpha 0 (clear) and its child `mask`
  (ScreenMask, OverlayMaskController): no dimming and no box; the content
  lies over the stage between the mask rows.
- content: coinsBlock, lblRevive, image (Revive_pop), btnDontinueCoins (the
  coin button), btnClose (bottom centre, 38 units up, 32 x 32, Close 14 x 14 in
  #f7ff00), timeBar (132 x 146, Radial_bar #fff600 with a pixel fill).
  btnContinueVideo is an ad: dropped.
- The port takes the TotM port's pointer for its buttons (D-pad focus with
  the cyan frame, the analog stick's cross, X acts on release, X / O hide
  it), as for the settings popups.

## StarsEffectController

- starsColor yellow; prefabs Star_1, Star_2, Star_3 (x 3 weight); a star on an
  even-unit grid place; ctor rate 50 a second on the 160 x 284 canvas (the port
  scales it to the screen's area).
- SpriteEffect: Star_1 4 frames, Star_2 5 frames at 10 fps, Star_3 one frame at
  0.5 fps (2 s); prefab sizes 5, 7, 7 units.
- The port derives a star's kind, place and birth from its number, so the
  effect keeps no state.

## Open

- Revive popup closed by timeout: whether a sound plays is unverified.
- The splash hold (1.5 s) and the settings pause are the port's choices, not
  read from the game.
