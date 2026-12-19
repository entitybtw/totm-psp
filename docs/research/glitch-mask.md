# The "glitch" mask (AnimatedMask / ScreenMaskController)

Sources: the WebGL reference `build/webgl-ref/data.unity3d` (prefabs, sprites,
CanvasScaler) and the Android Tomb of the Mask 1.15.1 package data. The same
classes are used in both builds.

## Look
- `AnimatedMask` = Image black, alpha 0.784 (popups) + child `image_mask` =
  tiled 16x16 sprite `ScreenMask` (rows: 2 clear / 2 black, ppu 100),
  material `ui_animated_mask` (shader HappyMagenta/UI/AnimatedMask: v +=
  0.125 when fract(_Time.y * 5) > 0.5 = half a period shift every 0.1 s;
  AnimationClip `ScreenMask` swaps ScreenMask/ScreenMaskInvert at 10 fps).
- CanvasScaler (OverlayLoading): ScaleWithScreenSize, reference 1125 x 2436,
  match height, reference ppu 100 -> 1 texel = 1 UI unit; the PSP port draws
  1 UI unit = 1 px (app.c RX), so stripes are 2 px, period 4 px.

## ScreenMaskController (type 10372; fields: maskAnimation +0x18)
- get_opacity 0xb52470 / set_opacity 0xb524e8: alpha of the own Image AND
  of maskAnimation's Image both = v (opacity 1 = solid black).
- FadeOutAndDisable(bool) 0xb525c8: own Image DOFade(0, 2.0).SetEase(Linear)
  .OnComplete(disable); maskAnimation Image DOFade(0, 1.0).SetDelay(1.0)
  .SetEase(InQuad = 5). (0x15b7ca0 = SetEase: stores the ease at +0xb4;
  0x15b7b50 = SetDelay.) No FadeIn method exists.
- Only callers: LogoScreenController.Start (0xbf9ed4) and its
  StartGameRoutine (MoveNext 0x100df14). No other screen uses it.

## LogoScreenController
- Start: objects +0x28 (logo) and +0x30 (tap to play) SetActive(false),
  mask +0x20 SetActive(true) + set_opacity(1), StartCoroutine.
- StartGameRoutine: wait for the loader flag; something(0.3) (volume?);
  7 clouds: x random -200..130, y -60 + 15 i, speed random 8..12;
  WaitForSeconds(0.1); play clip +0x50 (the logo sound, 1, 1); logo
  SetActive(true) + Animator.Play; WaitForSeconds(2.0); mask
  FadeOutAndDisable(true) + music clip +0x48 (2.0 s fade); wait while the
  mask is active; wait for two async loads; tap-to-play SetActive(true) +
  Animator.Play (TapToPlayAppear).
- So the logo screen is black for 2.1 s, then comes out of black in 2 s
  (stripes opaque for the first second, fading out in the second).

## PSP port (src/totm/app.c)
- glitch_mask(dim, stripes): the look above.
- popups: dim 0.784 (Popup_and_Loading_Layer, PopupSaveGame 0.6 per its
  controller).
- The title (app.c draw_intro, research/webgl-title.md) plays the mask's
  FadeOut(2, 1) over its own scene, as the WebGL logo screen: black
  1 - t/2, stripes 1 for t < 1 then 1 - (t-1)^2. The former PSP-only reveal
  at the title -> Welcome/Home hand-over (glitch_reveal) is removed: WebGL
  has none there.
