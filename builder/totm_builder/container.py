"""The game data container the engine reads (src/platform/data.h)."""
from __future__ import annotations

import struct

MAGIC = b'TOTMDAT1'
NAME = 24


def pack(entries: dict) -> bytes:
    names = sorted(entries)
    head = 12 + len(names) * (NAME + 8)
    off = (head + 63) & ~63
    table, body = bytearray(), bytearray()
    for name in names:
        raw = name.encode('ascii')
        if len(raw) >= NAME:
            raise ValueError('entry name too long: ' + name)
        data = entries[name]
        table += struct.pack(f'<{NAME}sII', raw, off + len(body), len(data))
        body += data
        while len(body) % 64:
            body += b'\0'
    return bytes(MAGIC + struct.pack('<I', len(names)) + table + b'\0' * (off - head) + body)


def unpack(blob: bytes) -> dict:
    if blob[:8] != MAGIC:
        raise ValueError('not a game data container')
    (n,) = struct.unpack_from('<I', blob, 8)
    out = {}
    for i in range(n):
        raw, off, size = struct.unpack_from(f'<{NAME}sII', blob, 12 + i * (NAME + 8))
        out[raw.rstrip(b'\0').decode('ascii')] = blob[off:off + size]
    return out
