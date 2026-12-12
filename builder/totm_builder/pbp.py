"""EBOOT.PBP and PARAM.SFO reading and writing (the PSP's formats)."""
from __future__ import annotations

import struct

PBP_PARTS = ('PARAM.SFO', 'ICON0.PNG', 'ICON1.PMF', 'PIC0.PNG', 'PIC1.PNG', 'SND0.AT3', 'DATA.PSP', 'DATA.PSAR')


def read_pbp(blob: bytes) -> dict:
    """{part name: bytes} of an EBOOT.PBP"""
    if len(blob) < 40 or blob[:4] != b'\0PBP':
        raise ValueError('not an EBOOT.PBP')
    offs = list(struct.unpack_from('<8I', blob, 8)) + [len(blob)]
    if offs != sorted(offs) or offs[0] < 40:
        raise ValueError('damaged EBOOT.PBP')
    return {name: blob[offs[i]:offs[i + 1]] for i, name in enumerate(PBP_PARTS)}


def write_pbp(parts: dict) -> bytes:
    head = bytearray(b'\0PBP' + struct.pack('<I', 0x10000))
    body = bytearray()
    offs = []
    for name in PBP_PARTS:
        offs.append(40 + len(body))
        body += parts.get(name) or b''
    head += struct.pack('<8I', *offs)
    return bytes(head + body)


def make_sfo(title: str, disc_id: str = 'TOTM00001', version: str = '01.00') -> bytes:
    """a homebrew game's PARAM.SFO (the fields mksfo writes)"""
    entries = [  # key, value (str -> UTF-8 text, int -> u32), max length
        ('BOOTABLE', 1, 4),
        ('CATEGORY', 'MG', 4),
        ('DISC_ID', disc_id, 16),
        ('DISC_VERSION', '1.00', 8),
        ('PARENTAL_LEVEL', 1, 4),
        ('PSP_SYSTEM_VER', '1.00', 8),
        ('REGION', 0x8000, 4),
        ('TITLE', title, 128),
        ('APP_VER', version, 8),
    ]
    entries.sort(key=lambda e: e[0])
    keys, data, index = bytearray(), bytearray(), bytearray()
    for key, value, size in entries:
        if isinstance(value, int):
            raw, fmt, length = struct.pack('<I', value), 0x0404, 4
        else:
            raw = value.encode('utf-8')
            if len(raw) >= size:
                raise ValueError(f'{key} is too long ({len(raw)} bytes, at most {size - 1})')
            raw += b'\0'
            fmt, length = 0x0204, len(raw)
        index += struct.pack('<HHIII', len(keys), fmt, length, size, len(data))
        keys += key.encode('ascii') + b'\0'
        data += raw + b'\0' * (size - len(raw))
    while len(keys) % 4:
        keys += b'\0'
    key_off = 20 + len(index)
    return bytes(b'\0PSF' + struct.pack('<IIII', 0x101, key_off, key_off + len(keys), len(entries))
                 + index + keys + data)


def read_sfo(blob: bytes) -> dict:
    if blob[:4] != b'\0PSF':
        raise ValueError('not a PARAM.SFO')
    _, key_off, data_off, n = struct.unpack_from('<IIII', blob, 4)
    out = {}
    for i in range(n):
        ko, fmt, length, _, do = struct.unpack_from('<HHIII', blob, 20 + 16 * i)
        key = blob[key_off + ko:blob.index(b'\0', key_off + ko)].decode('ascii')
        raw = blob[data_off + do:data_off + do + length]
        out[key] = struct.unpack('<I', raw)[0] if fmt == 0x0404 else raw.rstrip(b'\0').decode('utf-8')
    return out
