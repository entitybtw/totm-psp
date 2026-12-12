"""The game's optional features, detected in the user's APK.

A feature is on when the APK has the data it runs on (found by the economy
extraction, economy.extract) and every sprite it draws.  When it is off the
builder leaves its art out of the EBOOT, packs neutral tables in its place
(economy.pack) and writes its bit as 0 in the "economy" entry; the engine then
hides it (src/arcade/game.h TM_FEAT_*, tm_features).

Versions differ in what they ship and in where they keep the data, not only in
their version number, so nothing here looks at the version: each feature is
decided from what the extraction actually found.

To add a feature: an entry here (a new bit), its TM_FEAT_* in game.h and the
engine's check where it draws or runs it.
"""
from __future__ import annotations

from typing import Callable, NamedTuple


class Feature(NamedTuple):
    bit: int
    has_data: Callable[[dict], bool] | None   # economy.extract() output -> the data is there (None: art only)
    sprites: frozenset                        # APK sprites only this feature draws
    title_sprites: frozenset = frozenset()    # the same, kept at their rect place (assets.TITLE_SPRITES)


FEATURES = {
    # ScreenMain BtnMissions, PopupMissions (MissionsSettings, or the
    # DataManager code tables of versions without it)
    "missions": Feature(
        1, lambda e: bool(e.get("missions")),
        frozenset({"Missions_icon", "Mission_1_Map_1", "Mission_2_Arcade_1", "Mission_3_Dots", "Mission_4_Stars",
                   "Mission_5_Map_2", "Mission_6_Map_3", "Mission_7_Arcade_2", "Mission_8_Spin"})),
    # ScreenMain LevelProgress (XP bar) and PopupNewLevel
    "levels": Feature(
        2, lambda e: bool(e.get("constants", {}).get("level_xp")),
        frozenset({"Exp_bar", "Exp_bar_back", "Eagle", "Pop_up_new_level"}),
        frozenset({"new_level_%d" % i for i in range(1, 15)})),
    # WallSwitcherController / WallSwitchController art (tiles 25-27; absent
    # from versions whose LevelTileType has no switches)
    "wall_switches": Feature(
        4, None,
        frozenset({"wall_switcher_%d" % i for i in range(4)} | {"wall_switch_%d" % i for i in range(6)})),
}


def apk_sprite_names(env) -> set:
    return {o.peek_name() for o in env.objects if o.type.name == "Sprite"}


def detect(econ: dict, sprites: set, log=print) -> dict:
    """{feature: on} from the extracted economy data and the APK's sprite names."""
    on = {}
    for name, f in FEATURES.items():
        data = f.has_data is None or f.has_data(econ)
        lacking = sorted((f.sprites | f.title_sprites) - sprites)
        on[name] = data and not lacking
        if data and lacking and f.has_data is not None:
            log(f"feature {name}: data found but sprites missing ({', '.join(lacking[:5])}); left out")
    log("features: " + ", ".join(f"{n} {'on' if v else 'off'}" for n, v in on.items()))
    return on


def bits(on: dict) -> int:
    return sum(FEATURES[n].bit for n, v in on.items() if v)


def all_on() -> dict:
    return {n: True for n in FEATURES}


def left_out(on: dict) -> tuple[set, set]:
    """(sprites, title sprites) of the features that are off"""
    off = [FEATURES[n] for n, v in on.items() if not v]
    return set().union(*(f.sprites for f in off)), set().union(*(f.title_sprites for f in off))
