"""
totm/extract.py -- asset extractor for the "Tomb of the Mask" family.

    PYTHONPATH=builder python3 -m totm_builder extract <game.apk | game.xapk | dir> [out_root] [--ui=other.apk]
    PYTHONPATH=builder python3 -m totm_builder extract --both <tom.apk> <color.xapk> [out_root]
    PYTHONPATH=builder python3 -m totm_builder extract --audio <game.apk | game.xapk> [out_dir]
    PYTHONPATH=builder python3 -m totm_builder extract --levels <game.apk | game.xapk> [report_dir]

Writes build/<Game>/game.pak (what the PSP runtime loads) plus previews.

Method
------
The titles are Unity/IL2CPP: the *code* is not extractable, the *data* is.  This
tool pulls out

  * the level grids  - TextAsset "stages" (TOM, 550 records) / "levels" (Color)
  * the wall art     - SpriteAtlas "_tiles" / "game_tiles": the 6x6 autotile
                       quarter sprites every wall is assembled from
  * the object art   - SpriteAtlas "_objects" / "game_objects"
  * the player art   - Sprites "<skin>_Char_<anim>_<n>"

The C runtime supplies the rules (dash until a wall, pickups, hazards, exit).
"""

from __future__ import annotations

import json
import os
import re
import sys

try:
    import UnityPy
except ImportError:  # pragma: no cover
    sys.exit("UnityPy missing: pip install UnityPy")

from . import level_versions
from .audio import extract_audio_banks
from .font import extract_font
from .levels import write_sections
from .pak import GAME_COLOR, GAME_TOM, build_game
from .preview import preview
from .sprites import OBJ_ROLES, UI_ROLES, all_sprites
from .unity import env_text_assets, extract_unity

# --------------------------------------------------------------------------
# main
# --------------------------------------------------------------------------
def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    if argv[1] == "--audio":
        if len(argv) not in (3, 4):
            raise SystemExit("Usage: python -m totm_builder extract --audio <game.apk | game.xapk> [out_dir]")
        extract_audio_banks(argv[2], argv[3] if len(argv) == 4 else "build/audio")
        return 0
    if argv[1] == "--levels":
        return level_versions.main([argv[0]] + argv[2:])
    if argv[1] == "--sections":
        if len(argv) not in (3, 4):
            raise SystemExit("Usage: python -m totm_builder extract --sections <tom.apk> [out_dir]")
        env = UnityPy.load(extract_unity(argv[2]))
        for o in env.objects:
            if o.type.name == "TextAsset":
                d = o.read()
                if d.m_Name == "sections":
                    b = d.m_Script
                    if isinstance(b, str):
                        b = b.encode("utf-8", "surrogateescape")
                    write_sections(b, argv[3] if len(argv) == 4 else "build/TombOfTheMask")
                    return 0
        raise SystemExit("no sections TextAsset found")
    if argv[1] == "--both":
        if len(argv) not in (4, 5):
            raise SystemExit("Usage: python -m totm_builder extract --both <tom.apk> <color.xapk> [out_root]")
        tom, color = argv[2:4]
        out = argv[4] if len(argv) == 5 else "build"
        rc = main([argv[0], tom, out])
        if rc:
            return rc
        return main([argv[0], color, out, "--ui=" + tom])
    inp = argv[1]
    out_root = "build"
    ui_from = None
    args = [a for a in argv[2:] if not a.startswith("--ui=")]
    for a in argv[2:]:
        if a.startswith("--ui="):
            ui_from = a.split("=", 1)[1]
    if args:
        out_root = args[0]

    unity = extract_unity(inp)
    print(f"[*] unity    : {unity} ({os.path.getsize(unity)} bytes)")

    env = UnityPy.load(unity)

    text = env_text_assets(env)

    # Levels: found by name or by shape (level_versions.find_level_blob), cell
    # values mapped onto the runtime's numbering by LevelTileType name, read
    # from this package's own metadata; unknown values are reported, kept.
    blob_name, levels = level_versions.find_level_blob(text)
    if not levels:
        raise SystemExit("no level blob found (stages / levels / any grid TextAsset)")
    if blob_name == "stages" or "sections" in text:
        game_id, name, goal = GAME_TOM, "TombOfTheMask", 0
    else:
        game_id, name, goal = GAME_COLOR, "TombOfTheMaskColor", 1
    meta_ver, enum = level_versions.tile_table(inp)
    if not enum:
        print("    ! LevelTileType not readable: values used as 1.15.1's", file=sys.stderr)
    rep, remap = level_versions.version_report(inp, blob_name, levels, enum, meta_ver)
    levels = level_versions.apply_remap(levels, remap)
    print("[*] levels   : " + level_versions.summary(rep))
    if game_id == GAME_TOM and len(levels) != 550:
        print(f"    ! {len(levels)} stages (1.15.1 has 550)", file=sys.stderr)

    print(f"[*] game     : {name}   {len(levels)} levels   goal={goal}")
    for i in range(min(3, len(levels))):
        f, w, h, c = levels[i]
        print(f"    lv{i}: {w}x{h} flag={f} cells={len(c)}")

    sprites = all_sprites(env)
    print(f"[*] art      : {len(sprites)} sprites")
    tiles = {n: im for n, im in sprites.items()
             if re.match(r"^(\d_)?(Wall|Corner|Inner)_|^Secret_|^Spikes_|"
                         r"^Corner_spikes_|^M_Spikes_|^Corner_M_spikes_|^Wheel_",
                         n)}
    objects = {n: im for n, im in sprites.items()
               if re.match(r"^(Dot|Coin|Star|Exit|Portal|Tramplin|Cannon|Ice|"
                           r"Rotor|fish|Bat|Teeth|Timer_wall|Platform|Freeze|"
                           r"Magnet|Scores|Monkey|Scull|Snake|M_Spikes_attack|"
                           r"LevelExit|Rock|Bullet|lightning|wall_bg)", n)}
    if not tiles:
        raise SystemExit("no tile sprites found")
    print(f"             : {len(tiles)} wall parts, {len(objects)} objects")

    # --- player frames ---
    pat = re.compile(r"^(\d+)_Char_(idle|run|flight|arrive|long_jump)_(\d+)$")
    charsprites = {n: im for n, im in sprites.items() if pat.match(n)}

    skins = {}
    for n, im in charsprites.items():
        m = pat.match(n)
        if not m:
            continue
        skins.setdefault(int(m.group(1)), {}).setdefault(
            m.group(2), []).append((int(m.group(3)), im))

    player_anims, skin_used = {}, None
    for skin in sorted(skins):
        anims = {k: [im for _, im in sorted(v)] for k, v in skins[skin].items()}
        if anims.get("idle") and anims.get("run"):
            player_anims, skin_used = anims, skin
            break
    print(f"[*] player   : skin {skin_used} "
          + ", ".join(f"{k}={len(v)}" for k, v in player_anims.items()))

    # --- the game's own pixel font (ASCII + Cyrillic -> the UI needs no art) --
    font = extract_font(env)
    if font:
        fa, fg, fm = font
        print(f"[*] font     : {len(fg)} glyphs, {fa.size[0]}x{fa.size[1]}, "
              f"ascent={fm[0]} cap={fm[1]} line={fm[2]}")
    else:
        print("[*] font     : none found")

    out = os.path.join(out_root, name)
    pak_path = os.path.join(out, "game.pak")
    if "sections" in text:
        write_sections(text["sections"], out)

    # The menus need the logo and the buttons, which live in the sprite set.
    # Color ships a reduced set, so a title may borrow the other title's chrome
    # (--ui=<other package>) instead of going without a logo.
    ui_sprites = dict(sprites)
    if ui_from:
        uenv = UnityPy.load(extract_unity(ui_from))
        for k, v in all_sprites(uenv).items():
            ui_sprites.setdefault(k, v)

    A, wall, spikes, mspikes, objs, res = build_game(
        levels, tiles, objects, player_anims, game_id, name, pak_path, goal,
        font, ui_sprites)
    print(f"[+] pak      : {res['pak']} ({res['bytes']} bytes, "
          f"{res['levels']} levels, {res['sprites']} sprites, "
          f"{res['glyphs']} glyphs)")

    for idx in (0, 30, 4):
        if idx < len(levels):
            preview(A, wall, objs, levels, idx,
                    os.path.join(out, f"preview_level{idx}.png"))
    A.img.save(os.path.join(out, "atlas.png"))
    if font:
        font[0].save(os.path.join(out, "font.png"))

    with open(os.path.join(out, "manifest.json"), "w") as f:
        json.dump({"game": name, "game_id": game_id, "goal": goal,
                   "levels": len(levels), "sprites": res["sprites"],
                   "pak_bytes": res["bytes"],
                   "player_frames": res["player_frames"],
                   "player_anims": res["player_anims"],
                   "glyphs": res["glyphs"],
                   "wall_styles": len(wall),
                   "objects": [r for r, _ in OBJ_ROLES],
                   "ui": [r for r, _, _ in UI_ROLES]}, f, indent=2)
    return 0
