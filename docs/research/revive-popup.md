# PopupSaveGame (revive) - SaveGameController

Source: APK 1.15.1 `lib/arm64-v8a/libil2cpp.so` + `global-metadata.dat`
`build/webgl-ref/data.unity3d` for the prefab, clip names and AnimationClips.
reading the package only; the WebGL build's own code (reference) was not re-read (the
old /tmp dump is gone), the Android code is assumed to be the same.

Addresses (RVA): Start 0xb480c4, Update 0xb48ae0, Save 0xb48da4,
BtnSaveCoinsPressed 0xb49014, Close 0xb496ec (BtnExitPressed = `b Close`),
CloseArcade 0xb49a28, `<ShowContent>d__44.MoveNext` 0x1018f04,
`<HideContentAndClose>d__45.MoveNext` 0x1018218, .ctor 0xb49b74,
`DataManager.get_reviveTimeout` 0xab0d8c (`fmov s0, #5.0`).

Instance fields (offset: name): 0x18 _blockHeader, 0x20 backgroundTransform,
0x28 blockAnimationTransform, 0x30 lblHeaderTransform, 0x38
btnSaveVideoTransform, 0x40 btnSaveCoins, 0x48 btnExitTransform, 0x50
_btnSaveVideo, 0x58 _lblRevivesValue, 0x60 _lblHeader, 0x68 screenMask, 0x70
barTimeout, 0x78 animationMan, 0x80 imageRevives, 0x88 animationSkull, 0x90
barTimeoutMask, 0x98 saveAudio, 0xa0 exitAudio, 0xa8 gameOverAudio, 0xb0
_closed, 0xb8 sizes, 0xc0 screenType, 0xc4 revivesRest, 0xcc timeout, 0xd0
time, 0xd4 timeoutActive, 0xd8 coinsShop. WebGL clip names on the
component: Rescue_yes, Rescue_no, Game_over.

## Start

- timeout = reviveTimeout = 5 s; time = 0.
- sizes = {(114,124), (114,106), (114,106), (114,76)}.
- revivesRest = revivesCount - DataManager[0x104] (revives used).
- screenType: !tutorialComplete -> 1; else revivesRest <= 0 -> 3; else
  playPassActive -> 2; else 0.
- btnSaveCoins active iff type 0 (caption param reviveCost); video button
  skipit icon iff skipits >= 1 and type 0; type 1/2 change its caption.
- animationMan active iff type != 3, imageRevives iff 0/2, animationSkull iff
  3, btnExit iff 0/2. Header key: type 3 "GAME OVER" (str.gameOver), else
  "REVIVE".
- background: anchoredPosition (0, 68 - sizes[type].y / 2) (top at 68),
  sizeDelta (300, 2), inactive. blockAnimation x = 200, btnExit x += 200,
  lblHeader x = -200, btnSaveVideo x = 200, btnSaveCoins x = -200 (they slide
  in sideways). barTimeout inactive. Then ShowContent, ShowCoinsCounter
  (BlockHeader coins visible).

## ShowContent (coroutine states)

0. screenMask FadeTo(0.6, 0.3) linear; wait 0.2.
1. background active; wait 0.1.
2. UI.PlayPopupSound(1.0) (UIController clip "PopUp"); background ResizeTo
   (w - 6, h + 8) in 0.06 linear; wait 0.06.
3. ResizeTo (w, h) 0.06; content MoveTo its places linear 0.06; wait 0.06.
4. 0.03 s easeIn moves; wait 0.03.
5. type 3: animationSkull trigger Animate, CloseArcade. Else touches on and,
   for type 0/2, barTimeout active, timeoutActive = true.

## Update

While timeoutActive, coinsShop == null and timeout > 0: time += dt; at
timeout -> Close. barTimeoutMask.fillAmount = time / timeout (fills 0 -> 1).

## Endings

- Close (timeout, X): animationMan trigger Sad, exitAudio (Rescue_no),
  SaveGameResults, HideContentAndClose(1.0 s).
- BtnSaveCoinsPressed: ChangeCoinsCountBy(-reviveCost); failure ->
  ShowCoinsShop; else PlayBuySound, Save.
- Save: trigger Happy, HideContentAndClose(0.6 s), revivesRest - 1 shown,
  saveAudio (Rescue_yes).
- CloseArcade (type 3): gameOverAudio (Game_over), SaveGameResults,
  HideContentAndClose(1.0 s).
- HideContentAndClose: barTimeout off, wait the delay, PlayPopupSound(1.4),
  background ResizeTo (w - 6, h + 8) easeOut, content out by 200, ...

## AnimationClips (WebGL bundle, 12 fps sprite keys)

- ReviveManIdle (loop, 10 fps): Revive_pop_1..5.
- ReviveManHappy (0.667 s): Revive_1..8.
- ReviveManSad (1.0 s): Give_up_1..12.
- ReviveSkull (0.917 s): GameOver_1..11.
Key values recorded from the clip: key 1 for the first two steps,
then key k, key 0 at the end (as recorded; not cross-checked in a player).

## PSP port (src/totm/app.c draw_revive)

- No adverts: btn_continueVideo left out; cell_coins in its layout place.
- not recorded: the 0.03 s settle moves (state 4) and the exact hide timings
  (taken as the show run backwards in 0.3 s).
- Layout gap: cells_container is a centred VerticalLayoutGroup (no padding or
  spacing) but the background's top is fixed at 68, so the two do not line up
  for every type (GAME OVER would fall under the 76-unit box). The port keeps
  the type-0 cell top (57) for type 3. Needs a check against the running game.
- Revive_2 moved: it is not a show sound. PlayerController.Resurrect
  (0xec8fe0) ends with PlayAudioClip(reviveAudio, field 0xb8); the WebGL
  PlayerController clip list (MaskDefault, Landing, Death, New_zone,
  New_zone_landing, Portal, StoneStart, Win, Trampoline, Revive, Coin, Dot,
  Ice, Star_pick_up, Scull) puts "Revive" in that slot; the APK's only such
  clip is Revive_2. Played when the popup has gone and play resumes.
  BtnSaveCoinsPressed also calls UI.PlayBuySound (Buy) before Save.
- The per-second tick was a guess and is gone.

## After the popup (WebGL reference, 2026-12-01)

- GiveUp (12707; from Update on timeout, BtnClosePressed, AnimateContent
  for type 2): PrepareToExit (7002) -> GameHudController.
  FadeOutContentAndEnableGates (17670: FadeMusicOut, HUD HideContent ->
  <HideContentCoroutine>d__66: scale pulse 1.1 over 0.05 s, wait 0.05 s,
  PlayPopupSound(1.4)), then PopupController.Close.
- DestroyPopup: SaveGameResults; by type set_gameState(5) or (2).
- PopupStageDefeat (StageDefeatController): header STAGE n + close,
  DEFEAT, energy cell (energy refill, Game_over when energy is lost),
  gift chest cell (video / remote free flag), REPLAY. BtnReplayPressed ->
  PrepareToRestart, BtnClosePressed -> PrepareToExit.
- PlayerController.Resurrect (29876): reviveAudio only; nearby objects
  are removed with GameSuperObject.RemoveWithEffect (particles, no sound).

## Timer ring (2026-12-01)

- radialBar: Image Radial_bar (12x12, Sliced, border 5, white), Mask with the
  graphic hidden; stretched to img_background + 8. The sprite's opaque band
  is 2 px (corners rounded), so the ring is 2 px wide, 2 px clear of the
  background edge.
- progressBar (child, barTimeoutMask): pixel, yellow, Filled, Radial360,
  fillAmount 1, clockwise false, origin 2 (Top). Update sets fillAmount =
  time / timeout, so the ring grows from 12 o'clock towards the left.
