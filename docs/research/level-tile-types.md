# LevelTileType (Android TOM 1.15.1 global-metadata.dat)

Read from the field default values of enum `LevelTileType` (metadata v27; the
low byte of each stored value is the enum value; parser: see next.md session
2026-11-30). Names in order with values:

None 0, Enter 1, Exit 2, Wall 3, Star 4, WallEmpty 5, BonusDoor 6, Ice 7,
Spikes 8, MSpikes 98, Coin 19, Scull 20, Dot 31, ColorTile 32, ZoneExit 43,
Fish 102, WallSwitcher 25, WallSwitchOn 26, WallSwitchOff 27, PortalH1..7
49..55, PortalV1..7 61..67, TramplinUL/UR/DL/DR, Cannon*, Bat*, Platform*,
BonusWall, BonusTeeth*, CloseBrick, LightBall1..6 (24, 36, 48, ...),
LightBallTrigger1..6 (23, 35, 47, ...), MonkeysTrigger1..3, SnakeEnter/Exit/
Trigger1..6, Powerup*, RotationCW/CCW, TimerWall, Player.
(Exact low bytes of the later entries: re-run the parser; only 0..32, 43, 98,
102 and 23..27/35/47 were checked against stage data.)

Classes: WallSwitcherController, WallSwitchController,
LevelLoader.AddWallsSwitchers - behaviour not recorded (ARM64 lib needed).

Stage data (test/totm_stage_tiles_test.c over 550 Android stages): tiles
25/26/27 from stage 351 on (111/1133/1683 cells); 59 and 71 once on stage 530
= LightBallTrigger4/5 (23 + 12 k, as make_balls reads them); triggers
23/35/47/59/71 are invisible by design.
