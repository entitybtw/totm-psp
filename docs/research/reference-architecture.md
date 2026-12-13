# the reference project: architecture notes for the C rewrite

Source: `python3 tools/dump_scripts.py <project.sb3>` (pseudocode).
Author credit (from the project's Credits popup): reference project 100% made by
jloau in 2024; original game & sounds: Playgendary Limited.

## Sprites
- Stage: global vars/lists, click loop, timers (TIMER, GameTIMER, FPS ->
  GameSpeed), backdrop switching, ColorEffects animation, resumegame countdown.
- Intro: StartGame title animation (clones: watercolor, waterblack, 20 stars,
  6 clouds, tower+boat, shadow). Click -> "TotM : LaunchGame" -> anim 1 s ->
  backdrop Home (or Welcome on first run, #Welcome?).
- Game UI (1028 costumes): immediate-mode GUI drawn with pen + stamp every
  frame; map rendering (Display Map | Fixed/Collectables/Special/Effects/Trail,
  Lava); popups; Home (tabs map/shop/editor, LevelList, Mask List); Game HUD.
- Editor: level editor + level loading/decoding (LoadLevelFromDefault etc.).
- Sounds: 43 sounds, broadcast "Sound : X" handlers, music.
- Engine: TickLoop (Tick/s = 100), Tick, PlayerInteractions, CheckBlock |
  Fixed/Special/Collectables, TickMap | Item (teleporter, trampoline, ice,
  moving block, trap zone, cannon, buzzsaw, bat, monkey, fish, snake, ball...).

## Coordinates
- Stage 480x360, y up. PSP mapping: scale 272/360, centred (src/reference.h).
- Map: a tile is 12 * MapZoom stage units (MapZoom 1..3, "map size | xN"),
  screen pos = (X - MapX) * 12 * MapZoom; tile costumes stamped at
  size 50 * MapZoom % (art is 24 px at 1x). Camera MapX/MapY eases to Px/Py
  by 1/8 per tick (cam pos).

## GUI protocol (ported in src/common/ui.c)
- Buttons: pressed if Action == CurrentClick or (mouse down, clickable,
  CurrentClick == '' and inside). Stage loop: on press CurrentClick = '';
  while down, a >5 px move turns it into 'Scroll' (unless 'Slider'); on
  release a non-Scroll CurrentClick is dispatched: 'HomeLevelNNN' ->
  CurrentLevel = letters 10..12, broadcast HomeLevel; 'Mask..'/'MaskBuy..' ->
  mask select/buy; otherwise broadcast CurrentClick.
- Colour codes "CCCBBBGGG": effects colour -100+CCC, brightness -200+BBB,
  ghost -100+GGG. Text = Game UI costumes named by the character, size =
  FontSize*100%, advance FontSize*(1+CharacterSpacing[#ch]).
- Popups: `_ui popup list` records "#ID | width | height | title | rows...";
  rows: '-' separator, 'buttonXY'/'ButtonXY' (X-th of Y) type text action,
  'SetButtonXY' toggle bound to TotM Settings, 'starsX', 'dotsX', 'dotsY',
  'wallX', 'slider' label min max var action, other strings = wrapped text.
  PopUp? 1 opens; DisplayProgress eases 0 -> 0.5 -> 1 (transition/popup).
- Popups and Loading Layer: black dot size 1000 with transparency
  100*(0.5-DP)*2, then the popup or the loading animation.

## Data
- Default Levels: 100 reference-encoded stages (Editor decodes). Maintainer
  scope: Android levels are the level source; map Android tiles onto reference
  items (Map | Fixed: wall/pics/trap/limit/mblock temp; Map | Collectables:
  dot/coin/star; Map | Special: exit, teleporter, trampoline, ice, moving
  block, cannon, buzzsaw, bat, monkey, fish, snake1-3, trap zone, arrow, ball).
  ToolListLength gives each item's record length.
- LevelStatistics[n] = "<stars><alldots>"; UnlockedLevels; Coins;
  Mask List = 5 per mask: name, owned, description, value, "c0"/"s80" price.
- TotM Settings: music, effects, hd graphics.
- The saved variable values in project.json are the author's session state;
  the first-run state must come from the ResetGame handler.

## WebGL reference for the 16:9 layout (2026-11-29)

From `/tmp/opencode/totm-web/data.unity3d` (Funox WebGL build; copy kept in
build/webgl-ref/, RectTransform dump in build/webgl-ref/ui_tree.txt) and the
Reference data:
- CameraViewController.UpdateCameraSize (reference): orthographic size =
  base while width/height >= 0.5625 (9:16); below that it is
  0.5625 * base / aspect. So the vertical view is fixed and wider screens show
  more horizontally. The PSP port keeps the reference's 360-unit stage height on
  272 px and extends the width to +-317.6 units (RES_HALF_W).
- UI is anchored to screen edges: ScreenMain header (20 units) at the top with
  level/progress at the left and BtnSettings at the top-right (-4,-20);
  ScreenHud: coins top-left (4,-12), score/stars top-centre (0,-12),
  BtnPause top-right (-5,-12), BtnShield bottom-left (21,21), powerup bars at
  the bottom. The port anchors its Home/HUD corner buttons to the 16:9 edges.
