#!/usr/bin/env python3
"""Check that a pak's levels are exactly the levels of an APK.

    .venv/bin/python tools/check_pak_levels.py <game.pak> <game.apk | game.xapk>

Decodes every level of the pak (RLE, v5 index) and compares flag, size and
every cell with the APK's level TextAsset (stages / levels), after the same
LevelTileType remap totm_extract.py applies.  Exit 0 when identical, 1 with
the differing level numbers otherwise.
"""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'builder', 'totm_builder'))
import UnityPy  # noqa: E402
import level_versions  # noqa: E402
from totm_extract import extract_unity  # noqa: E402


def pak_levels(path):
    d = open(path, "rb").read()
    if d[:8] != b"TOTMPK2\0":
        raise SystemExit("not a pak")
    h = struct.unpack_from("<37I", d, 8)
    out = []
    for i in range(h[24]):
        off, size, w, hh, flag = struct.unpack_from("<IIHHB", d, h[23] + i * 16)
        cells = bytearray()
        for at in range(off, off + size, 2):
            cells += bytes([d[at + 1]]) * d[at]
        out.append((flag, w, hh, bytes(cells)))
    return out


def apk_levels(pkg):
    env = UnityPy.load(extract_unity(pkg))
    text = {}
    for o in env.objects:
        if o.type.name != "TextAsset":
            continue
        try:
            a = o.read()
        except Exception:
            continue
        b = a.m_Script
        if isinstance(b, str):
            b = b.encode("utf-8", "surrogateescape")
        text.setdefault(a.m_Name, b)
    name, levels = level_versions.find_level_blob(text)
    _, enum = level_versions.tile_table(pkg)
    return name, level_versions.apply_remap(levels, level_versions.remap_for(enum))


def main(argv):
    if len(argv) != 3:
        print(__doc__)
        return 2
    a = pak_levels(argv[1])
    name, b = apk_levels(argv[2])
    bad = [i + 1 for i in range(max(len(a), len(b)))
           if i >= len(a) or i >= len(b) or a[i] != b[i]]
    print(f"pak {len(a)} levels, apk '{name}' {len(b)} levels, {len(bad)} differ")
    if bad:
        print("differ:", " ".join(map(str, bad[:60])) + (" ..." if len(bad) > 60 else ""))
        return 1
    print("IDENTICAL")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
