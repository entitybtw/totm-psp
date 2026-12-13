# UI screen status (Tomb of the Mask engine)

Which screens and popups the PSP engine has, where they live and how they were
checked. Updated 2026-12-08; replaces the earlier Switch-scene inventory (the
Switch UI tools and the `SWITCH_UI` build are gone; the builder reads the APK
only). Color is a separate engine: see `docs/COLOR.md`.

"Shot" = a screenshot from the `make test-psp` walk (`src/*.c`, `shot_*`).
A shot proves the screen opens and draws in PPSSPP; it does not prove a
visual match with the original or behaviour on a real PSP.

| Screen / popup | Code (`src/totm/app.c` unless noted) | Checked by | Known gaps |
| --- | --- | --- | --- |
| Splash, title, intro | `draw_intro`, title reveal | shots splash, title, title_logo, title_reveal_*, title_zoom | Title water differs (D5) |
| Welcome | `draw_welcome` | shot welcome | |
| Home hub (map / shop / arcade tabs) | `draw_home`, `draw_block_top`, `draw_coins_block`, `draw_level_block`, `draw_xp_bar` | shots home, home_reveal, arcade_tab | |
| Story map | stage carousel, `sm_coming_soon` ("new adventures are coming" after the last stage) | shots stage, nextstage, map_end, unlock_* | |
| Arcade node | `draw_arcade_node` | shot arcade | |
| PopupStageInfo | `draw_stage_info` | shots stageinfo, stageinfo_in/out | |
| Game HUD (story) | `draw_game` | shots game, powerups, traps, bats, snakes, ... | |
| Arcade game and HUD | `src/totm/arcade_mode.c`, `src/common/arcade_view.c`, `app_arcade_hud` | shots arcade, arc_* | Some arcade art incomplete (D3) |
| PopupPause (story and arcade) | `draw_pause`, `app_arcade_pause_*`, `hud_countdown` 3-2-1 | shots pause, resume, arc_pause, arc_resume(d) | |
| Settings / credits | pause and home cells, credits list | shots settings, credits; boot test `RESET_SETTINGS` | |
| PopupSaveGame (revive) | `draw_revive`, `app_arcade_revive_*`; story `src/totm/story.c` | shots revive, revive_in, arc_revive(_focus) | See `revive-popup.md` |
| PopupStageDefeat | not used | | On PSP a declined revive returns to the map (`app.c`, "no PopupStageDefeat") |
| PopupStageResults | `draw_results` | shots win, winstar_* | |
| PopupNewLevel | `draw_new_level` | shots newlevel, nl_eagle | "NEW MASK UNLOCKED" not shown |
| PopupMissions | `draw_missions` | shot missions | |
| PopupRoulette, chest, reward | `draw_roulette`, `draw_chest_button` | shots roulette, chest, reward, nodeprize_* | See `roulette.md` |
| Shop (masks, power-ups) | `draw_shop`, `shop_buy` | shots shop, shop_nav | |
| PopupNoCoins | `draw_nocoins` | shot nocoins (several languages) | Port's own popup and text (`port.notEnoughCoins`); neither supported APK has it |

Not ported: PvP screens and popups (no PvP mode), advertising and in-app
purchase screens (cut by design).

Open for the definition of done (`docs/NEXT.md` D2-D6): screenshot
comparison with the original, a listening pass for sounds, and a run on a
PSP-1000.
