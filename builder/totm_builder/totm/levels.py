"""
totm/levels.py -- the level vocabulary, the pak's collision classes and the
sections blob.

Level values (the original's LevelTileType, cross-checked against NumPlay's port
of the same code and against the official per-stage dot counts):

    0 empty      1 entrance   2 exit       3 wall       4 star
    5 inner      7 ice        8 spikes     12 close     19 coin/dot
    31 dot       49..55 portal H           61..67 portal V
    56,57,68,69 tramplins    73,74,85,97 cannons   76..79,88..91 bats/platforms
    98 trap spikes           102 fish       109,110 rotors   114 bonus wall
    121 timer wall           145..148 powerups             200 brick
"""

from __future__ import annotations

import os

# --------------------------------------------------------------------------
# level vocabulary
# --------------------------------------------------------------------------
T_EMPTY = 0
T_ENTER = 1
T_EXIT = 2
T_WALL = 3
T_STAR = 4
T_INNER = 5
T_ICE = 7
T_SPIKES = 8
T_COIN = 19
T_DOT = 31
T_PORTAL_H = 49
T_PORTAL_V = 61
T_MSPIKES = 98
T_TIMER = 121
T_BONUS_WALL = 114
T_BRICK = 200

# What stops a dash (the original's raycast layers).
SOLID = {
    T_WALL, T_INNER, T_SPIKES, T_MSPIKES, T_BONUS_WALL, T_BRICK,
    73, 74, 85, 97,          # cannons
    102, 109, 110,           # fish, rotors
}

# Drawn by the wall autotile (spikes draw themselves).
WALL_LOOK = {T_WALL, T_INNER, T_SPIKES, T_MSPIKES, T_BONUS_WALL, T_BRICK}

# Collision classes written into the pak's 256-byte table.
COLL_WALK = 0
COLL_SOLID = 1
COLL_STAR = 2
COLL_ENT = 3
COLL_EXIT = 4
COLL_COIN = 5
COLL_ICE = 6
COLL_SPIKE = 7

PICKUPS = {T_COIN, T_DOT}


def collision_of(v: int) -> int:
    if v == T_STAR:
        return COLL_STAR
    if v == T_ENTER:
        return COLL_ENT
    if v == T_EXIT:
        return COLL_EXIT
    if v in PICKUPS:
        return COLL_COIN
    if v == T_ICE:
        return COLL_ICE
    if v in (T_SPIKES, T_MSPIKES):
        return COLL_SPIKE
    if v in SOLID or v == T_TIMER:
        return COLL_SOLID
    return COLL_WALK


def parse_sections_blob(blob: bytes):
    """Arcade sections: [type, size, size cells of a 13-wide section]...
    Returns [(type, w, h, cells)]; types must be grouped in ascending order."""
    out, i = [], 0
    while i < len(blob):
        if i + 2 > len(blob):
            raise SystemExit(f"sections: truncated header at {i}")
        t, n = blob[i], blob[i + 1]
        if n == 0 or n % 13 or i + 2 + n > len(blob):
            raise SystemExit(f"sections: bad record size {n} at {i}")
        out.append((t, 13, n // 13, blob[i + 2:i + 2 + n]))
        i += 2 + n
    types = [r[0] for r in out]
    if types != sorted(types) or max(types) > 14:
        raise SystemExit("sections: types are not grouped 0..14")
    return out


def write_sections(blob: bytes, out_dir: str):
    secs = parse_sections_blob(blob)
    os.makedirs(out_dir, exist_ok=True)
    path = os.path.join(out_dir, "sections.bin")
    with open(path, "wb") as f:
        f.write(blob)
    print(f"[+] sections : {path} ({len(secs)} sections, {len(blob)} bytes)")
    return path
