#!/usr/bin/env python3
"""Read an enum's names and values from an IL2CPP global-metadata.dat.

    PYTHONPATH=builder python3 -m totm_builder.il2cpp_enums <global-metadata.dat | game.apk | game.xapk> [Enum]

Prints `name value` lines for the enum (default LevelTileType).

How: the enum's fields are found by their names, without decoding type
definitions (their layout changes between metadata versions): an enum is a
`value__` field followed by its constants, so the first run of fields named
`value__`, <first>, <second>... that matches the known leading constants is the
enum.  Its constants' values come from fieldDefaultValues ->
fieldAndParameterDefaultValueData: a raw little-endian int32 before metadata
v29, a compressed int32 from v29 on, and one raw byte for a byte enum (LevelTileType is one: level cells
are bytes), told apart by the constants' blob stride.

Checked on Tomb of the Mask 1.15.1 (v27) and Tomb of the Mask: Color 1.10.57
(v31).
"""
from __future__ import annotations

import os
import struct
import sys
import zipfile

META_MEMBER = "assets/bin/Data/Managed/Metadata/global-metadata.dat"

# Leading constants used to find an enum's field run (after value__).
SIGNATURES = {
    "LevelTileType": ["None", "Enter", "Exit", "Wall"],
}


def _read_nested(z: zipfile.ZipFile, want: str):
    names = z.namelist()
    if want in names:
        return z.read(want)
    for n in names:
        if n.endswith(".apk"):
            import io
            with zipfile.ZipFile(io.BytesIO(z.read(n))) as iz:
                if want in iz.namelist():
                    return iz.read(want)
    return None


def load_metadata(path: str) -> bytes:
    if zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as z:
            b = _read_nested(z, META_MEMBER)
        if b is None:
            raise SystemExit(f"{path}: no {META_MEMBER}")
        return b
    with open(path, "rb") as f:
        return f.read()


def _cuint(b: bytes, i: int):
    c = b[i]
    if c & 0x80 == 0:
        return c, i + 1
    if c & 0xC0 == 0x80:
        return ((c & 0x3F) << 8) | b[i + 1], i + 2
    if c & 0xE0 == 0xC0:
        return ((c & 0x1F) << 24) | (b[i + 1] << 16) | (b[i + 2] << 8) | b[i + 3], i + 4
    if c == 0xF0:
        return struct.unpack_from("<I", b, i + 1)[0], i + 5
    if c == 0xFE:
        return 0xFFFFFFFE, i + 1
    if c == 0xFF:
        return 0xFFFFFFFF, i + 1
    raise ValueError(f"bad compressed int at {i}")


def _cint(b: bytes, i: int):
    u, j = _cuint(b, i)
    if u == 0xFFFFFFFF:
        return -0x80000000, j
    return (-(u >> 1) - 1 if u & 1 else u >> 1), j


def metadata_version(meta: bytes) -> int:
    magic, ver = struct.unpack_from("<Ii", meta, 0)
    if magic != 0xFAB11BAF:
        raise SystemExit("not a global-metadata.dat")
    return ver


def _field_count(meta, typedefs, str_off, enum, field_start):
    """field_count of the type definition named `enum` whose fieldStart is
    field_start, or None if not found.  Located without the full struct
    layout: nameIndex is the record's first int32, and fieldStart is followed
    by 7 more int32 starts and then u16 method_count, property_count,
    field_count (v24..v31)."""
    off, size = typedefs
    key = (enum + "\0").encode()
    sidx = []
    at = meta.find(b"\0" + key, str_off)
    while at >= 0:
        sidx.append(at + 1 - str_off)
        at = meta.find(b"\0" + key, at + 1)
    for si in sidx:
        pat = struct.pack("<i", si)
        p = meta.find(pat, off, off + size)
        while p >= 0:
            if (p - off) % 4 == 0:
                for j in range(1, 16):
                    q = p + 4 * j
                    if struct.unpack_from("<i", meta, q)[0] == field_start:
                        return struct.unpack_from("<H", meta, q + 32 + 4)[0]
            p = meta.find(pat, p + 1, off + size)
    return None


def read_enum(meta: bytes, enum: str = "LevelTileType", first: list[str] | None = None):
    """Return [(name, value)] in declaration order, or [] if not found."""
    ver = metadata_version(meta)
    if not 24 <= ver <= 31:
        raise SystemExit(f"metadata v{ver} not supported (24..31)")
    pairs = struct.unpack_from("<40i", meta, 8)
    sec = lambda k: (pairs[2 * k], pairs[2 * k + 1])
    str_off, _ = sec(2)
    fdv_off, fdv_size = sec(7)
    data_off, _ = sec(8)
    fld_off, fld_size = sec(11)

    def name(idx):
        s = str_off + idx
        return meta[s:meta.index(b"\0", s)].decode("utf-8", "replace")

    nfields = fld_size // 12
    fname = [name(struct.unpack_from("<i", meta, fld_off + 12 * k)[0]) for k in range(nfields)]
    sig = ["value__"] + (first or SIGNATURES.get(enum, []))
    if len(sig) < 2:
        raise SystemExit(f"no signature for enum {enum}; pass its first constants")
    start = None
    for k in range(nfields - len(sig)):
        if fname[k:k + len(sig)] == sig:
            if start is not None:
                raise SystemExit(f"{enum}: field signature is ambiguous")
            start = k
    if start is None:
        return []
    count = _field_count(meta, sec(19), str_off, enum, start)
    defaults = {}
    for k in range(fdv_size // 12):
        fi, _ti, di = struct.unpack_from("<iii", meta, fdv_off + 12 * k)
        defaults[fi] = di
    run = []
    k = start + 1
    while k < nfields and k in defaults and (count is None or k < start + count):
        run.append((fname[k], defaults[k]))
        k += 1
    # Element size from the blob layout: a byte enum's constants sit one byte
    # apart.  The run ends where that stride breaks (the next type's fields).
    if len(run) >= 2 and run[1][1] - run[0][1] == 1:
        out = []
        for i, (n, di) in enumerate(run):
            if i and di != run[i - 1][1] + 1:
                break
            out.append((n, meta[data_off + di]))
        return out
    out = []
    for n, di in run:
        at = data_off + di
        v = struct.unpack_from("<i", meta, at)[0] if ver < 29 else _cint(meta, at)[0]
        out.append((n, v))
    return out


def main(argv):
    if len(argv) not in (2, 3):
        print(__doc__)
        return 2
    meta = load_metadata(argv[1])
    enum = argv[2] if len(argv) == 3 else "LevelTileType"
    vals = read_enum(meta, enum)
    if not vals:
        print(f"{enum} not found", file=sys.stderr)
        return 1
    print(f"# {os.path.basename(argv[1])}: metadata v{metadata_version(meta)}, "
          f"{enum}, {len(vals)} constants")
    for n, v in vals:
        print(f"{n} {v}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
