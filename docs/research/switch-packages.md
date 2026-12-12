# Switch package inventory

Read-only PFS0 inventory; neither package's contents have been decrypted.
Names and version labels are supplied by the files and are not independent
verification of the package contents or version.

* Base `Tomb of the Mask Switch NSP Base Game.nsp`: SHA-256
  `c4c18c7a966b6c66038fdccfd54566f272eb4fa75e42dd2120d50499e9a12e75`.
* Update `Tomb of the Mask Switch NSP Update v196608.nsp`: 52,964,800 bytes,
  SHA-256 `e4ff15cab453352e1359d83607fd2513a63e4ffb51708eac74081904e3bdcc1a`.
  PFS0 contains four NCA files (5,120; 52,556,800; 199,168; and 168,448
  bytes), a ticket, and a certificate. The largest NCA's header could not be
  opened by hactool without a keyset. The update and base each have an NCA
  of 168,448 bytes, but their SHA-256 hashes differ; equal size does not
  establish their type or contents.

The ticket names differ between packages, but this alone does not establish
whether the update can be applied to this base or what UI it changes. A valid
keyset and any applicable title keys, or already decrypted files, are needed
to inspect the NCA contents. Screenshots are an alternative visual reference.

## Extraction with supplied keys

With the supplied production keyset and each NSP's own ticket, hactool opened
the Program NCAs. The base RomFS/ExeFS and the update RomFS/ExeFS were
extracted separately; the update extraction used the base Program NCA. No
key material is recorded here. The extracted resources are temporary and are
not included in the PSP build.

This is a Unity IL2CPP build. The update's `scene_1` bundle contains 892
GameObjects and 788 RectTransforms, including `ScreenMain`, `ScreenStory`,
`ScreenShop`, `PopupSettings`, `PopupMissions`, `PopupRoulette`, and
`PopupPause`. UnityPy extracted 31 candidate UI hierarchies to
`/tmp/opencode/switch-private/switch-ui-hierarchies.json`. The `ui` bundle
contains 293 Sprite objects, including wheel, shop and mission art. These are
resource observations, not a verified runtime layout or feature list.

Comparing extracted base and updated RomFS bytewise found changes to `scene_1`,
`stages`, metadata and several other files, and an added `demo` bundle. The
`ui`, `hud`, and `main_menu_buttons` bundles are byte-identical in both
extractions. This does not prove the screens themselves are unchanged, since
their hierarchy is in the changed scene bundle. The update extraction completed
without reported errors; its correctness has not yet been independently
verified against a running console.

`ScreenMain` in the exported scene has three centered mode buttons, arcade,
story and PvP, with mission, shop, roulette and settings controls in the top
area. The PSP hub adapts this broad structure but is not an exact rendering:
arcade and PvP are explicitly unavailable and its icons come from the Android
pack. The Original shop is a browsing-only approximation: its values come from
the existing reference implementation, and purchases are disabled because item
effects are not yet connected to the PSP simulation. Scene transform data alone
does not establish navigation or runtime appearance.

## Unencrypted signature scan

A byte scan of both complete NSP files found no `UnityFS`, `UnityWeb`,
`global-metadata.dat`, `FSB5`, `RomFS`, `NCA2`, or `NCA3` signatures. This
does not rule out compressed or encrypted content. The base package contains
an additional plaintext PFS0 at byte 33168 inside its largest NCA, with
`NintendoLogo.png` (20,489 bytes) and `StartupMovie.gif` (51,019 bytes).
These appear to be platform startup assets, not evidence of the game's UI.
The update scan found no additional PFS0 or PNG signature. Copies of the two
plaintext assets were extracted under `/tmp/opencode/switch-public-logo/`;
the NSP was not modified.
