#!/usr/bin/env python3
"""The game's economy and balance data, read from the user's Tomb of the Mask
APK at build time: prices, powerups, XP, missions and masks.

    python3 economy.py <game.apk | game.xapk | economy.json> <out>

<out> ending in .json: the extracted data as JSON (data/economy/ keeps the
reference versions for the tests); ending in .c: a C file holding the packed
data and loading it at start-up (host tests); anything else: the packed
"economy" data entry the builder puts in the EBOOT (src/arcade/economy.c reads
it).  Extraction needs UnityPy for the serialized settings.

Sources, all read from the APK (no hand tables):
* DataManager getters in libil2cpp.so (il2cpp_consts.py): constants
  (`mov w0, #n; ret`), arrays built by RuntimeHelpers.InitializeArray, the
  level XP table (DataManager..ctor) and the powerup upgrade costs
  (DataManager.InitializeData);
* GameSettings._masksDataList (every MaskData: id, name, type, unlock
  level/cost, features) and MissionsSettings._missionsDataList (targets,
  rewards) from data.unity3d (il2cpp_serial.py);
* MaskFeatureType names from the metadata (il2cpp_enums.py).

Every value is written with the method or object it came from.  A getter
whose code is not a plain constant is recorded as such (`choice` = a
conditional between two constants; `uncertain` = the value on the
fall-through path after a conditional branch, not proven, not packed)
instead of being guessed.  Extraction fails if an expected getter is missing
or not understood, and packing fails when a table does not have the size the
engine (and the ARCADE.BIN save layout) expects, so another version cannot
silently produce partial data.  Mask features are mapped by their
MaskFeatureType *name*, so a version that renumbers the enum still maps right.
"""
from __future__ import annotations

import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import apk_manifest  # noqa: E402
import features  # noqa: E402
import il2cpp_consts as ic  # noqa: E402
import il2cpp_enums as ie  # noqa: E402
import il2cpp_methods as im  # noqa: E402
import il2cpp_serial as iser  # noqa: E402

MAGIC = b"TMECON3\0"
MAX_UPGRADES = 128      # src/arcade/game.h TM_UPGRADES_MAX
MAX_MASKS = 128          # src/arcade/economy.c TM_MASKS_MAX
FEATURES = {"MoreCoins": 1, "MoreAddicts": 2, "MoreFreezes": 3, "MoreMagnets": 4, "MoreBoosters": 5,
            "MoreBonusSections": 6, "NoSnakes": 7, "NoMonkeys": 8}

# name in the JSON -> DataManager getter, expected kind
CONSTS = {
    "shield_cost": "get_pwShieldCost",
    "shields_max": "get_pwShieldsCountMax",
    "shield_seconds": "get_pwShieldEffect",
    "revive_cost": "get_reviveCost",
    "revive_timeout": "get_reviveTimeout",
    # a tuple: the getter's names across versions (1.2.28 names in second place;
    # same slot in the getter order, same use)
    "revives_arcade": ("get_revivesCountArcade", "get_revivesCountStages"),
    "revives_story": "get_revivesCountStory",
    "chest_cost": "get_spinCost",
    "chest_cooldown": ("get_spinCooldown", "get_freeChestCooldown"),
    "free_chests_max": "get_spinMax",
    "roulette_coin_base": "get_rouletteMoneyBaseValue",
    "roulette_coin_min": "get_rouletteMoneyBoxMin",
    "roulette_coin_max": "get_rouletteMoneyBoxMax",
    "roulette_weight_coins": ("get_rouletteBoxChanceCoins", "get_rouletteBoxChanceMoney"),
    "roulette_weight_shield": "get_rouletteBoxChanceShields",
    "roulette_weight_energy": "get_rouletteBoxChanceEnergy",
    "roulette_win_chance": ("get_rouletteWinChances", "get_rouletteWinChance"),
    "all_dots_reward": "get_allDotsReward",
    "coin_chance": "get_coinChance",
    "bonus_coin_chance": "get_bonusCoinChance",
    "scull_chance": "get_scullChance",
    "powerup_cooldown": "get_powerupCooldown",
    "powerup_cooldown_var": "get_powerupCooldownVar",
    "powerup_weight_addict": "get_powerupAddictChance",
    "powerup_weight_freeze": "get_powerupFreezeChance",
    "powerup_weight_magnet": "get_powerupMagnetChance",
    "powerup_weight_score": "get_powerupScoreChance",
    "powerup_score_add": "get_powerupScoreAdd",
    "bonus_zone_cooldown": "get_zoneBonusCooldown",
    "bonus_zone_cooldown_var": "get_zoneBonusCooldownVar",
    "player_speed": "get_playerSpeed",
    "snake_speed": "get_snakeSpeed",
    "lava_speed_init": "get_lavaSpeedInit",
    "lava_speed_max": "get_lavaSpeedMax",
    "energy_max": ("get_energyMax", "get_energyMaxValue"),
    "energy_cooldown": "get_energyCooldown",
    "energy_refill_cost": "get_energyRefillCost",
}
ARRAYS = {
    "mask_unlock_cost": "MaskUnlockCost",   # 1.2.28 (1.15.1 uses MaskData.unlockCost)
    "powerup_seconds_coin_addict": "get_pwCoinAddictEffect",
    "powerup_seconds_freeze": "get_pwFreezeEffect",
    "powerup_seconds_magnet": "get_pwMagnetEffect",
    "powerup_seconds_score_booster": "get_pwScoreBoosterEffect",
}
_XP_OK = lambda v: len(v) >= 10 and v[0] == 0 and v == sorted(v)   # noqa: E731
# arrays built inside a bigger method: (methods tried in order, element type, check)
INIT_ARRAYS = {
    "level_xp": ((".ctor",), "i64", _XP_OK),
    "upgrade_cost": (("InitializeData", ".ctor"), "i32", lambda v: 3 <= len(v) <= 20 and v == sorted(v)),
}
# tables written as a string literal the code splits (1.2.28 get_levelTargets:
# "0 1000 3600 ..."); used when INIT_ARRAYS found nothing
LITERAL_TABLES = {
    "level_xp": ("get_levelTargets", " ", _XP_OK),
}
# MissionsSettings flags per MissionType name (1.15.1 data).  Versions without
# MissionsSettings (1.2.28) build missions in DataManager code, which keeps
# only targets and rewards; their flags are taken from here by name.
MISSION_RULES = {
    "CompleteStage": (False, True, False), "PlayArcade": (False, False, True),
    "CollectDots": (False, False, True), "CollectStars": (False, False, True),
    "CompleteStageNoRevive": (False, True, False), "CollectAllDots": (False, False, True),
    "GainPoints": (True, False, True), "PlayRoulette": (False, False, True),
}   # name: (in_one_run, match_value, repeatable)
# the Unity settings objects read (absent ones are skipped): masks, colours and
# missions
SETTINGS = ("GameSettings", "MissionsSettings", "GameController")


def _method(img, names):
    """("DataManager.name", addr) of the first getter of `names` this version has."""
    for n in (names,) if isinstance(names, str) else names:
        hits = img.tab.get(f"DataManager.{n}")
        if hits and hits[0][0]:
            return f"DataManager.{n}", hits[0][0]
    return None


def _one(img, names, missing, limit=400):
    """(name, addr, describe result), or None when this version has no such
    getter (recorded in `missing`; the runtime keeps its own default for it)."""
    got = _method(img, names)
    if got is None:
        missing.append(f"DataManager.{names if isinstance(names, str) else names[0]}")
        return None
    return got[0], got[1], img.describe(got[1], limit)


def _ints(text, sep):
    try:
        return [int(x) for x in text.split(sep)]
    except ValueError:
        return None


def _code_missions(img, meta, schema):
    """Missions a version builds in code (1.2.28): DataManager..ctor fills a
    string[] with one "t1:t2:..." target list per MissionType, and
    ActiveMissionsInfo a string[] of the rewards per target index."""
    ctor, act = _method(img, ".ctor"), _method(img, "ActiveMissionsInfo")
    if not ctor or not act or "MissionType" not in schema.by_name:
        return None
    names = [n for n, _v in sorted(ie.read_enum(meta, "MissionType", ["CompleteStage", "PlayArcade"]),
                                   key=lambda x: x[1])]

    def lists(arr, sep):
        vals = [arr.get(i) for i in range(len(arr))]
        out = [_ints(v, sep) if v is not None else None for v in vals]
        return out if all(out) else None

    tgt = [t for a in img.strings(ctor[1])[1] if len(a) == len(names)
           for t in [lists(a, ":")] if t and all(x == sorted(set(x)) for x in t)]
    rew = [[r[0] for r in rr] for a in img.strings(act[1])[1] for rr in [lists(a, ":")]
           if rr and all(len(r) == 1 for r in rr)]
    if len(tgt) != 1 or len(rew) != 1:
        raise SystemExit(f"code missions: {len(tgt)} target tables, {len(rew)} reward tables")
    tgt, rew = tgt[0], rew[0]
    if any(len(t) > len(rew) for t in tgt) or any(n not in MISSION_RULES for n in names):
        raise SystemExit(f"code missions: unexpected shape {names} {tgt} {rew}")
    return [{"type": k, "in_one_run": MISSION_RULES[n][0], "match_value": MISSION_RULES[n][1],
             "repeatable": MISSION_RULES[n][2], "targets": [[v, rew[i]] for i, v in enumerate(t)]}
            for k, (n, t) in enumerate(zip(names, tgt))]


# MaskData sprite lists -> the engine's animations (src/common/mask.h MASK_*, in this order)
MASK_ANIMS = (("idle", "spritesIdle"), ("run", "spritesRun"), ("jump", "spritesJump"),
              ("long_jump", "spritesLongJump"), ("arrive", "spritesArrive"))


def _ref_name(owner, pptr, kind):
    """The name of the `kind` object a MaskData PPtr points to; None if unset."""
    o = iser.pptr_target(owner, pptr)
    if o is None:
        return None
    if o.type.name != kind:
        raise SystemExit(f"MaskData: a {kind} reference points to a {o.type.name}")
    return o.peek_name()


def extract(apk):
    meta, lib = im.load_pair(apk)
    img = ic.Image(meta, lib)
    out = {"source": {}, "constants": {}, "notes": {}}
    info = apk_manifest.package_info(apk)
    out["package"], out["version"] = info.get("package"), info.get("versionName")
    out["apk"] = os.path.basename(apk)
    out["metadata_version"] = img.md.ver
    missing = []
    schema = iser.Schema(img)
    import totm_extract  # UnityPy; data.unity3d or the loose Data files
    found = iser.find_monobehaviours(totm_extract.extract_unity(apk), set(SETTINGS))
    for cls in ("GameSettings", "MissionsSettings"):
        n = len(found.get(cls, []))
        if n > 1 or (n == 0 and cls in schema.by_name):
            raise SystemExit(f"{cls}: {n} objects in the Unity data")
        if n == 0:
            missing.append(cls)   # the class does not exist in this version
    unity = {}   # class -> (path_id, UnityPy object, fields) of the single object
    for cls in SETTINGS:
        if len(found.get(cls, [])) == 1:
            pid, raw, obj = found[cls][0]
            unity[cls] = (pid, obj, iser.read_monobehaviour(schema, raw, cls)[1])

    for key, m in CONSTS.items():
        got = _method(img, m)
        res = img.describe(got[1]) if got else []
        if len(res) == 1 and res[0][0] in ("const", "choice"):
            v = res[0][1] if res[0][0] == "const" else {"choice": list(res[0][1:])}
            out["constants"][key], out["source"][key] = v, f"{got[0]} {got[1]:#x}"
        elif got is None:
            missing.append(f"DataManager.{m if isinstance(m, str) else m[0]}")
        elif len(res) == 1 and res[0][0] in ("const?", "choice?"):
            # only the fall-through path was followed: kept for reference, not used
            out.setdefault("uncertain", {})[key] = {"fall_through": [v if isinstance(v, (int, float)) else str(v)
                                                                      for v in res[0][1:]]}
            out["source"][key] = f"{got[0]} {got[1]:#x}"
        else:
            raise SystemExit(f"{got[0]} {got[1]:#x}: not a constant getter ({res})")
    for key, m in ARRAYS.items():
        if key in out["constants"]:
            continue
        got = _one(img, m, missing)
        if got is None:
            continue
        m, addr, res = got
        arr = [r for r in res if r[0] == "array"]
        if len(arr) != 1:
            raise SystemExit(f"{m}: expected one constant array, got {res}")
        out["constants"][key] = arr[0][2]
        how = "indexed by mask index" if key == "mask_unlock_cost" else "indexed by upgrade level, clamped"
        out["source"][key] = f"{m} {addr:#x} ({how})"
    for key, (methods, elem, ok) in INIT_ARRAYS.items():
        if key in out["constants"]:
            continue
        for m in methods:
            got = _method(img, m)
            if got is None:
                continue
            addr = got[1]
            cand = [r[2] for r in img.describe(addr, 4000) if r[0] == "array" and r[1] == elem and ok(r[2])]
            if len(cand) > 1:
                raise SystemExit(f"{got[0]}: {len(cand)} candidate {key} arrays")
            if cand:
                out["constants"][key] = cand[0]
                out["source"][key] = f"{got[0]} {addr:#x} ({elem} array)"
                break
        else:
            lt = LITERAL_TABLES.get(key)
            got = lt and _method(img, lt[0])
            cand = [v for t in (img.strings(got[1])[0] if got else []) for v in [_ints(t, lt[1])] if v and lt[2](v)]
            if cand and all(c == cand[0] for c in cand):
                out["constants"][key] = cand[0]
                out["source"][key] = f"{got[0]} {got[1]:#x} (string literal)"
            else:
                missing.append(f"DataManager {key} table")
    # a bare `csel wzr, 200` is reported by value; record what the branch tests
    if isinstance(out["constants"].get("revive_cost"), dict):
        out["notes"]["revive_cost"] = "choice [0, x]: 0 while a DataManager byte getter is < 13 (tutorial)"

    gpid, _, gs = unity["GameSettings"]
    gobj = unity["GameSettings"][1]
    if "MaskFeatureType" in schema.by_name:
        ftypes = [n for n, _v in sorted(ie.read_enum(meta, "MaskFeatureType", ["None", "MoreCoins"]),
                                        key=lambda x: x[1])]
        out["mask_feature_types"] = ftypes
    else:
        missing.append("MaskFeatureType")
    masks = gs["_masksDataList"]
    # MaskData fields differ between versions (1.2.28: index/indexInShop, no
    # id/disabled/unlockCost/features/color); absent ones are null + listed.
    for f in ("id", "disabled", "unlockCost", "features", "customColor"):
        if masks and f not in masks[0]:
            missing.append(f"MaskData.{f}")
    out["masks"] = [{
        "id": m.get("id", m.get("index")), "name": m["name"], "disabled": m.get("disabled"),
        "type": m["type"], "level_to_unlock": m["levelToUnlock"], "unlock_cost": m.get("unlockCost"),
        "features": [[f["type"], f["value"]]
                     for f in m.get("features", []) if f["type"]],
        # MaskData.get_mainColor: `color` when customColor, else GameSettings.yellowColor (null here)
        "main_color": m["color"] if m.get("customColor") else None,
        **({"index_in_shop": m["indexInShop"]} if "indexInShop" in m else {}),
        # the shop / roulette name: MaskData.nameKey (1.15.1), else str.char.name.<id>
        "name_key": m.get("nameKey") or f"str.char.name.{m.get('id', m.get('index'))}",
        # the art and the move sound the mask's PlayerController uses, by Unity name, in the game's order
        "sprites": {a: [_ref_name(gobj, x, "Sprite") for x in m.get(f, [])] for a, f in MASK_ANIMS},
        "jump_audio": _ref_name(gobj, m.get("jumpAudio"), "AudioClip"),
    } for m in masks]
    out["source"]["masks"] = f"data.unity3d GameSettings (path_id {gpid}) _masksDataList"
    # Without MaskData.unlockCost (1.2.28) the price is DataManager.MaskUnlockCost(
    # BlockMaskController.maskIndex = the mask id): arr[id] when id < len(arr), else 0.
    arr = out["constants"].get("mask_unlock_cost")
    if isinstance(arr, list):
        for m in out["masks"]:
            if m["unlock_cost"] is None and isinstance(m["id"], int):
                m["unlock_cost"] = arr[m["id"]] if 0 <= m["id"] < len(arr) else 0
        out["source"]["masks"] += "; unlock_cost = mask_unlock_cost[id], 0 past its end"
    # the colours: GameSettings (1.15.1), else the GameController scene object
    # (1.2.28: the same three colours, wall pairs as mainColors[i] / subColors[i])
    src = gs
    if "_wallColors" not in gs and len(found.get("GameController", [])) == 1:
        cpid, craw, _ = found["GameController"][0]
        _, gc = iser.read_monobehaviour(schema, craw, "GameController")
        if len(gc.get("mainColors") or []) == len(gc.get("subColors") or []) > 0:
            src = dict(gc, _wallColors=[{"first": a, "second": b}
                                        for a, b in zip(gc["mainColors"], gc["subColors"])])
            out["source"]["colors"] = f"data.unity3d GameController (path_id {cpid}) mainColors/subColors"
    colors = {k[1:]: src[k] for k in ("_yellowColor", "_greenColor", "_freezeColor") if k in src}
    if colors:
        out["colors"] = colors
    if "_wallColors" in src:
        out["wall_colors"] = [[w["first"], w["second"]] for w in src["_wallColors"]]
    missing += [f"GameSettings.{k}" for k in ("_yellowColor", "_greenColor", "_freezeColor", "_wallColors")
                if k not in src]
    if "MissionsSettings" not in found:
        out["missions"] = _code_missions(img, meta, schema) or []
        if out["missions"]:
            out["source"]["missions"] = ("DataManager..ctor string[] targets per MissionType, ActiveMissionsInfo "
                                         "rewards; flags by MissionType name (MISSION_RULES)")
        if missing:
            out["missing"] = missing
        return out
    mpid, _, ms = unity["MissionsSettings"]
    out["missions"] = [{
        "type": d["type"], "in_one_run": d["inOneRun"], "match_value": d["matchValue"],
        "repeatable": d["repeatable"], "targets": [[t["target"], t["reward"]] for t in d["targets"]],
    } for d in ms["_missionsDataList"]]
    out["source"]["missions"] = f"data.unity3d MissionsSettings (path_id {mpid}) _missionsDataList"
    if missing:
        out["missing"] = missing
    return out


def shop_masks(d):
    """The masks the PSP has, in the shop's order (MaskData.indexInShop when
    the version has it, else the list's order); disabled ones left out."""
    ms = [m for m in d.get("masks") or [] if not m.get("disabled")]
    return sorted(ms, key=lambda m: m.get("index_in_shop", 0)) if all("index_in_shop" in m for m in ms) else ms


def mask_art_names(d):
    """{res.pak "Android" entry name: Unity sprite name} of every mask frame:
    mask<position in shop_masks>_<animation><frame from 1> (src/common/mask.c)."""
    out = {}
    for i, m in enumerate(shop_masks(d)):
        for a, _ in MASK_ANIMS:
            for k, n in enumerate((m.get("sprites") or {}).get(a) or [], 1):
                if k <= 32 and n:
                    out[f"mask{i}_{a}{k}"] = n
    return out


def mask_clips(d):
    """The masks' move clips (MaskData.jumpAudio) by AudioClip name."""
    return sorted({m["jump_audio"] for m in shop_masks(d) if m.get("jump_audio")})


def _need(cond, msg):
    if not cond:
        raise ValueError(f"economy: {msg}")


def _rgb(c):
    return sum(round(min(max(v, 0.0), 1.0) * 255) << (16 - 8 * i) for i, v in enumerate(c[:3]))


def pack(d, log=print, on=None) -> bytes:
    """The extracted data -> the "economy" data entry (layout: src/arcade/economy.c).
    on: {feature: on} (features.detect); default: every feature whose data is
    there.  An off feature's tables are packed neutral (no mission is ever
    ready, the player stays at level 1) at their usual size, so the save
    layout and its checks do not change."""
    c = d["constants"]
    if on is None:
        on = {n: f.has_data is None or f.has_data(d) for n, f in features.FEATURES.items()}

    def num(key, kind=int):
        v = c.get(key)
        if isinstance(v, dict) and "choice" in v:   # a conditional: the non-tutorial / non-premium value
            v = max(v["choice"])
        _need(isinstance(v, (int, float)), f"{key} is not a proven constant ({v!r})")
        return kind(v)

    xp = c.get("level_xp") if on["levels"] else [0] + [0xFFFFFFFF] * 19
    _need(len(xp or []) == 20, f"level_xp has {len(xp or [])} entries, the engine expects 20")
    # the upgrade levels are the APK's: n prices, n + 1 durations (level 0 .. n)
    up = c.get("upgrade_cost") or []
    _need(0 < len(up) <= MAX_UPGRADES, f"upgrade_cost has {len(up)} entries, the engine holds 1..{MAX_UPGRADES}")
    secs = [c.get(k) or [] for k in ("powerup_seconds_coin_addict", "powerup_seconds_freeze",
                                     "powerup_seconds_magnet", "powerup_seconds_score_booster")]
    _need(all(len(s) == len(up) + 1 for s in secs),
          f"powerup_seconds_* must have {len(up) + 1} levels (one more than upgrade_cost)")
    _need(all(0 < v < 256 for s in secs for v in s), "powerup seconds out of uint8 range")
    ms = sorted(d.get("missions") or [], key=lambda m: m["type"]) if on["missions"] else \
        [{"type": t, "in_one_run": False, "match_value": False, "repeatable": False,
          "targets": [[0xFFFFFFFF, 0]] * 7} for t in range(8)]
    _need([m["type"] for m in ms] == list(range(8)), "missions must be types 0..7")
    _need(all(1 <= len(m["targets"]) <= 7 for m in ms), "a mission type needs 1..7 targets (save: 8-bit mask)")
    wc = d.get("wall_colors") or []
    _need(len(wc) == 13 and all(len(pr) == 2 for pr in wc), "wall_colors must be 13 pairs")
    _need("freezeColor" in (d.get("colors") or {}), "GameSettings._freezeColor is missing")
    names = d.get("mask_feature_types")
    _need(names, "MaskFeatureType is missing")

    b = bytearray(MAGIC)
    b += struct.pack("<I", features.bits(on))
    b += struct.pack("<4H", num("shield_cost"), num("shields_max"), num("shield_seconds"), num("revive_cost"))
    b += struct.pack("<f2BHI", num("revive_timeout", float), num("revives_arcade"), num("revives_story"),
                     num("chest_cost"), num("chest_cooldown"))
    b += struct.pack("<5BH", num("roulette_coin_base"), num("roulette_coin_min"), num("roulette_coin_max"),
                     num("roulette_weight_coins"), num("roulette_weight_shield"), num("all_dots_reward"))
    b += struct.pack("<2i", round(num("coin_chance", float) * 65536), round(num("bonus_coin_chance", float) * 65536))
    b += struct.pack("<4f", num("powerup_cooldown", float), num("powerup_cooldown_var", float),
                     num("bonus_zone_cooldown", float), num("bonus_zone_cooldown_var", float))
    b += struct.pack("<4h", num("powerup_weight_addict"), num("powerup_weight_freeze"),
                     num("powerup_weight_magnet"), num("powerup_weight_score"))
    b += struct.pack("<B", num("powerup_score_add"))
    b += struct.pack("<26I", *(_rgb(x) for pr in wc for x in pr))
    b += struct.pack("<I", _rgb(d["colors"]["freezeColor"]))
    b += struct.pack("<20I", *xp)
    b += struct.pack(f"<B{len(up)}H", len(up), *up)
    b += bytes(v for s in secs for v in s)
    pad = [[0, 0]] * 7
    b += struct.pack("<56I", *(t[0] for m in ms for t in (m["targets"] + pad)[:7]))
    b += struct.pack("<56H", *(t[1] for m in ms for t in (m["targets"] + pad)[:7]))
    b += bytes(len(m["targets"]) for m in ms)
    b += bytes(int(bool(m["repeatable"])) for m in ms)
    b += bytes(2 if m["match_value"] else 1 if m["in_one_run"] else 0 for m in ms)

    masks = shop_masks(d)
    _need(0 < len(masks) <= MAX_MASKS, f"{len(masks)} masks, the engine holds 1..{MAX_MASKS}")
    b += struct.pack("<I", len(masks))
    dropped = set()
    for m in masks:
        fs, desc = [], []
        for t, v in m.get("features") or []:
            n = names[t] if 0 <= t < len(names) else f"#{t}"
            desc.append((t, v))         # the shop's text: str.char.description.<t>, every feature
            if n in FEATURES:
                fs.append((FEATURES[n], v))
            else:
                dropped.add(n)
        _need(len(desc) <= 3, f"mask {m['name']}: more than 3 features")
        _need(all(isinstance(v, int) and 0 <= v < 256 for _t, v in desc), f"mask {m['name']}: a feature value is not a byte")
        fs += [(0, 0)] * (3 - len(fs))
        desc += [(0, 0)] * (3 - len(desc))
        name = m["name"].encode("utf-8")
        _need(0 < len(name) < 64, f"mask name {m['name']!r}")
        _need(isinstance(m.get("unlock_cost"), int) and isinstance(m.get("level_to_unlock"), int)
              and isinstance(m.get("id"), int), f"mask {m['name']}: id, level or cost is missing")
        mc = m.get("main_color")
        b += struct.pack("<B", len(name)) + name + b"\0"
        b += struct.pack("<hbbH6BBI", m["id"], m["type"], m["level_to_unlock"], m["unlock_cost"],
                         *(x for f in fs for x in f), 0 if mc is None else 1, 0 if mc is None else _rgb(mc))
        b += bytes(x for f in desc for x in f)
        for s in (m.get("name_key") or f"str.char.name.{m['id']}", m.get("jump_audio") or ""):
            e = s.encode("utf-8")
            _need(len(e) < 64, f"mask {m['name']}: string {s!r} too long")
            b += struct.pack("<B", len(e)) + e + b"\0"
        # frames per animation (MASK_ANIMS order); the art is in res.pak as mask_art_names().
        # Extracted from an APK every mask has idle frames; older JSON without "sprites" packs none.
        _need("sprites" not in m or (m["sprites"].get("idle") and all(m["sprites"].get("idle"))),
              f"mask {m['name']}: no idle sprites")
        b += bytes(min(len(m.get("sprites", {}).get(a) or []), 32) for a, _ in MASK_ANIMS)
    if dropped:
        log("economy: mask features without a PSP effect: " + ", ".join(sorted(dropped)))
    return bytes(b)


def c_source(blob: bytes, origin: str) -> str:
    """A C file that loads `blob` before main() (host tests link it instead of the data container)."""
    rows = ",\n".join("  " + ", ".join(str(x) for x in blob[i:i + 24]) for i in range(0, len(blob), 24))
    return (f"/* Generated by builder/totm_builder/economy.py from {origin}. Do not edit. */\n"
            '#include <stdio.h>\n#include <stdlib.h>\n#include "arcade/game.h"\n'
            f"static const uint8_t blob[{len(blob)}] = {{\n{rows}\n}};\n"
            "__attribute__((constructor)) static void load_economy(void)\n{\n"
            '    if (!tm_economy_load(blob, sizeof blob)) { fputs("economy data rejected\\n", stderr); abort(); }\n'
            "}\n")


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    src, path = argv[1], argv[2]
    if src.endswith(".json"):
        with open(src) as f:
            d = json.load(f)
    else:
        d = extract(src)
    if os.path.dirname(path):
        os.makedirs(os.path.dirname(path), exist_ok=True)
    if path.endswith(".json"):
        with open(path, "w") as f:
            json.dump(d, f, indent=1, ensure_ascii=False)
            f.write("\n")
        print(f"{path}: {len(d['constants'])} values, {len(d['masks'])} masks, {len(d['missions'])} missions")
        return 0
    try:
        blob = pack(d)
    except (ValueError, KeyError) as e:
        raise SystemExit(str(e)) from None
    if path.endswith(".c"):
        with open(path, "w") as f:
            f.write(c_source(blob, src))
    else:
        with open(path, "wb") as f:
            f.write(blob)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
