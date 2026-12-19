# Economy and balance data read from the APK (TOM 1.15.1)

Notes on `com.playgendary.tom` 1.15.1 (metadata v27; artifact hashes in
`economy-notes.md`). Extracted by `builder/totm_builder/totm/economy.py` into
`data/economy/com.playgendary.tom-1.15.1.json`; every value there carries the
entry or Unity object it came from. Nothing below was observed at
runtime (no Android device).

## How the values were found

* Method entries: `builder/totm_builder/il2cpp/methods.py` (metadata
  types/methods -> Assembly-CSharp's code-gen module in the native library;
  pointers are R_AARCH64_RELATIVE addends). Addresses match the entries in
  `economy-notes.md` (e.g. `get_pwShieldCost` 0xaae434, `get_reviveCost`
  0xab0d68).
* Getters: `builder/totm_builder/il2cpp/consts.py` evaluates straight-line routines. Arrays:
  `il2cpp_array_new_specific(TypeInfo usage, n)` then
  `RuntimeHelpers.InitializeArray(arr, FieldInfo usage)`; usages are interpreted
  as (type << 29 | index << 1 | 1), FieldInfo -> fieldRefs -> Il2CppType
  (MetadataRegistration.types) -> `<PrivateImplementationDetails>` field ->
  its RVA data in fieldAndParameterDefaultValueData.
* Two arrays come from bigger methods; the store target was checked by hand:
  `InitializeData` stores the upgrade costs at `this+0x78`, read by
  `PowerupUpgradeCost` (0xaae43c); `.ctor` stores the XP table at
  `this+0x118`, read by `CalculateLevelWithAllScore` (0xaad3a8).
* `GameSettings` (resources.assets path_id 4018) and `MissionsSettings`
  (4020): `builder/totm_builder/il2cpp/serial.py`, field types from the metadata, Unity
  binary serialization rules; both objects are consumed to the last byte.

## Results vs the NumPlay hand tables the PSP used before

Same: level XP (20), upgrade costs (9), powerup seconds per level (4 x 10),
shield 200 / max 10 / 30 s, revive 200 / 5 s / 3 arcade / 1 story, chest 200 /
14400 s, coin chance 0.05, bonus coin chance 0.3, powerup cooldown 5 + 5,
bonus zone 40 + 20, powerup weights 10 each, roulette 25 x 8..12, weights 7/4.

Different (NumPlay's tables are from another, older version):
* Masks: 40 entries (41 records, none disabled; ids 0..35, 407, 2007, 2708,
  10001). Classic unlock levels are Cyclop 2, Crow 4, Dog 6, Kitty 8, Pirate
  10, Rabbit 12, Shapito 14, Skull 17, Voodoo 20 (NumPlay 2, 2, 3, 4, 5, 6, 6,
  8, 9). Koala, Piggy, Robot, Froggy, Knight, Agent are type 2/3 with level
  -1 and cost 0 (not sold for coins; NumPlay: 5000 each). Types 4 (cost 0,
  level 0) and 5 (cost 1..20, probably another currency) are event/season
  masks - their unlock path is NOT resolved. Some features differ (Koala +10 %
  coins, Piggy +10 % addicts, Froggy +10 % magnets added). One feature type
  NumPlay lacks: FanClub (mask "nikandr"), no PSP effect.
* Missions: type 3 has a 7th tier (55) and type 5 has 7 tiers (… 20, 30);
  NumPlay had 6 and 5. Rewards are per target (all 25/50/50/75/75/100/100).
  Repeatable = types 1, 2, 3, 5, 6, 7 (the old hard-coded list agreed);
  matchValue (exact) = types 0, 4; inOneRun = type 6.

Conditional (recorded, not used): `get_reviveCost` = 0 while a DataManager
byte getter is < 13 (tutorial), else 200; `get_rouletteBoxChanceEnergy` 0/2
(premium); `get_rouletteWinChances` and `get_scullChance` have branches the
evaluator does not follow (`uncertain` in the JSON).

## What the PSP build uses (build/economy.c)

`tm_eco` constants, `tm_level_xp`, `tm_upgrade_cost`, `tm_powerup_secs`, the
mission tables (goal, reward, levels, repeatable, rule) and `tm_masks`.
The arcade applies the features of the worn reference mask when its name
matches an APK mask (any case): 17 of the 21 reference masks match; eye, jloau,
leopard, screamy have no APK data and play without features. The reference
shop's masks (prices, stage unlocks, coin multipliers) stay the reference
project's Mask List, per scope. ASSUMED (from NumPlay, not recorded): how each
feature changes the run (apply_mask: +v % coin chances, -v % cooldowns, +v %
weight). Not used: lava/player/snake speed (NumPlay's own units), energy,
skipits, coin packs, offers.
