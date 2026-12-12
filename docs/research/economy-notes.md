# Economy and shop investigation

This is evidence for the specific Android builds supplied with this project,
not a specification for every release. Addresses below are ARM64 ELF virtual
addresses / RVAs (image base 0). A method name and an address alone do not
establish its complete behaviour. Runtime behaviour, remotely supplied data,
and serialized configuration still need independent verification.

## Artifacts

| Game | Artifact | SHA-256 |
| --- | --- | --- |
| TOM | `global-metadata.dat` | `f00102247c2fbcc082d175201910382fa557a23b4763a6783137b817c4032ce3` |
| TOM | `lib/arm64-v8a/libil2cpp.so` | `82673417d22bbb8ae0735479c743e1bec5f7d5c25cc80eadfd06acf6c799a3ef` |
| Color | `global-metadata.dat` | `3350f2e64f3f3dc2524870d7c8511d00d02e5083e53b1f9cd87ddeb28279c91e` |
| Color | `lib/arm64-v8a/libil2cpp.so` | `cee2c108bcc59ad6fd2f75d03cc7ad8ed695724eafb3ec4bab785d8a3b6cd8aa` |

these associations are structural evidence, not proof of runtime execution.
objects; their field names must not be guessed from offsets alone.

## Pickups

* TOM `DotController.ApplyReward` at `0xab4fac` adds three 32-bit values
  loaded from offsets `0x100`, `0x318` and `0x58` in three objects, passing the
  sum to `DataManager.set_currentScore` (`0xaaea44`). `set_currentScore` stores
  its argument at DataManager offset `0x100`; `GameController.get_scoreMultiplier`
  reads `0x318`, and `get_coinMultiplier` reads `0x310`. If the signed value
  at the dot controller's `0x5c` is at least one, the code multiplies it by
  `coinMultiplier` and calls `DataManager.ChangeCoinsCountBy` (`0xa9fc50`).
  Metadata lists `additionalScoreValue` and `coinsValue` on `DotController`,
  but matching those names to offsets requires additional evidence.
* Color `DotController.ApplyReward` at `0x1cb7b04` tests a signed value at
  offset `0x64`; when positive, it multiplies that by a value at offset `0x280`
  in another object and calls `DataManager.IncrementCollectedCoins`
  (`0x1cb0a04`). No call to TOM's score setter is implied by this code.
  `GameController.get_coinMultiplier` (`0x1cb8fcc`) reads the same `0x280`
  offset. The identity of the dot field and the destination's persistence
  still need analysis.

* TOM `GameController.SaveGameResults` (`0x9836ec`) obtains `allScore`, adds
  the signed `currentScore` value at offset `0x100`, and passes the sum to
  `set_allScore` (`0xaad21c`), at `0x9838b0..0x9838d8`. This confirms the
  accumulation on that code path, not which lifecycle events invoke it or
  whether every aborted run is saved.

## Shops

* TOM has separate `ShopMasksController`, `ShopPowerupsController`, and
  `ShopResourcesController` classes. `ShopPowerupsController` includes
  `BuyShield` (`0xb9c33c`) and separate upgrade methods for coins addict,
  freeze, magnet, and score booster. Their existence does not establish price,
  cap, duration, or effects.
* In TOM `BuyShield`, a call to `DataManager.get_tutorialComplete`
  (`0xaa36d4`) selects a branch. On the true branch the code calls
  `get_pwShieldsCount` (`0xaad4fc`), adds one, and passes it to
  `set_pwShieldsCount` (`0xaad544`); the other branch increments a different
  field at offset `0x10c`. This function alone does not establish the full
  purchase transaction or its price: investigate `btnBuyShield`
  (`0xb9d17c`) and the relevant configuration before implementing it.
* In `btnBuyShield`, when `DataManager.get_tutorialStage` returns 5, the
  code calls `BuyShield` and advances the tutorial stage. Otherwise it calls
  `DataManager.get_pwShieldCost` (`0xaae434`), negates the result, and passes
  it to `ChangeCoinsCountBy`; it calls `BuyShield` only if that call returns
  true. `get_pwShieldCost` (`0xaae434`) returns the constant 200;
  `get_pwShieldsCountMax` (`0xaae544`) returns 10 and
  `get_pwShieldEffect` (`0xaae54c`) returns the float 30.0. These getters
  establish constants, not how the timer or inventory limit are enforced.
  `ChangeCoinsCountBy` (`0xa9fc50`) checks for a negative resulting balance
  on its debit path and returns false if insufficient; it also has a separate
  tutorial-dependent balance update path, so its persistence must not be
  assumed identical throughout the tutorial.

The linked TOM evidence record is
`ev_2079a14f95cac59f7ec8ba33f9f279aa5661d7300f0df361ad62d609e80561bc`.
All of these conclusions are from package notes, not observed execution.

## Roulette version difference

TOM's getters return base coin value 25 (`0xab0c10`), box minimum 8
(`0xab0c18`), box maximum 12 (`0xab0c20`), coin weight 7 (`0xab0c2c`)
and shield weight 4 (`0xab0c34`). `DataManager` constructs a six-entry
roulette-box weight array at `0xab0c78`; entries include dynamic mask weight,
7, 4, a conditional 0/2 and a conditional 0/1. `RouletteController.ProcessPrize`
(`0xb421c0`) consumes this array. The existing NumPlay-derived PSP code has
different 5/3 weights and lacks some outcomes; do not call it exact for this
APK. The routine takes `Random.Range(0, sum(weights))` and walks the array,
subtracting each weight until the result is negative. The first three active
entries correspond to mask, coins, and shield. The mask weight is the number
of locked masks, not a fixed 2; coin and shield weights are 7 and 4. A
fourth weight is zero when `premiumModeActive`, otherwise 2; a fifth is zero
when `playPassIsActive`, otherwise 1. Metadata lists the enum members in
order `Prize`, `Mask`, `Coins`, `Shield`, `Energy`, `Skipit`, `Undefined`;
the routine's switch and choice indices are consistent with energy and
skipit occupying those last two weighted entries. Their full effects and how
to represent these online-dependent features offline are still unresolved.
The coin branch uses `Random.Range(min, max + 1)`, thus the range includes
both 8 and 12. This is package notes of this build; do not apply partial
weights while silently dropping outcomes.
* Color has `PopupShopController` at separately linked addresses, including
  `UpdatePrices` (`0x1cead1c`), `BtnSmallPressed` (`0x1ceb240`),
  `BtnMediumPressed` (`0x1ceb2f8`), and `BtnLargePressed` (`0x1ceb3b0`).
  Names alone do not establish what can be bought or the pricing source.

## Reproduction

Extract the matching ARM64 library from each supplied APK (for Color, from
`config.arm64_v8a.apk` inside the XAPK). For each matching metadata/library
pair, run:

```sh
  --binary LIBRARY --detail summary --evidence_output evidence.json \
```

The code range in the example is for TOM only. The evidence and seed
outputs must be new paths; do not substitute a library from a different build.
Dynamic verification remains outstanding: no Android device was connected
when this investigation was performed.
