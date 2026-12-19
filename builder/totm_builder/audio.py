"""Audio conversion without external programs: FMOD FSB banks (fmod_toolkit),
WAV/OGG (soundfile), resampling (soxr). Everything ends as mono at 22050 Hz."""
from __future__ import annotations

import io
import struct

import numpy as np
import soundfile
import soxr

RATE = 22050


def _mono(data: np.ndarray, rate: int) -> np.ndarray:
    """float frames (n,) or (n, ch) at rate -> float32 mono at RATE"""
    if data.ndim == 2:
        data = data.mean(axis=1)
    data = data.astype(np.float32)
    if rate != RATE and len(data):
        data = soxr.resample(data, rate, RATE, quality='HQ').astype(np.float32)
    return data


def decode(blob: bytes) -> np.ndarray:
    """a WAV/OGG/FLAC file's bytes -> float32 mono at RATE"""
    data, rate = soundfile.read(io.BytesIO(blob), dtype='float32', always_2d=False)
    return _mono(data, rate)


def decode_fsb(blob: bytes) -> np.ndarray:
    """an FMOD FSB5 bank with one sound (Unity AudioClip resource) -> float32 mono at RATE"""
    import fmod_toolkit
    waves = fmod_toolkit.raw_to_wav(blob, 'clip', 1, RATE)
    if not waves:
        raise ValueError('FMOD could not decode the bank')
    return decode(next(iter(waves.values())))


def to_s16(data: np.ndarray) -> bytes:
    return (np.clip(data, -1.0, 1.0) * 32767.0).round().astype('<i2').tobytes()


def trim_silence(pcm: bytes) -> bytes:
    """drop trailing zero sample frames (e.g. a clip's authored start silence)"""
    while len(pcm) >= 2 and pcm[-2:] == b'\0\0':
        pcm = pcm[:-2]
    return pcm


# frames per write: libvorbis allocates a stack buffer as large as the first
# write (_preextrapolate_helper), so a whole music track in one call overflows
# an 8 MiB thread stack (the GUI builds on a QThread) and crashes the process
OGG_CHUNK = 16384


def _ogg_crc(page: bytes) -> int:
    """Ogg's CRC-32: polynomial 0x04c11db7, MSB first, no reflection, no final xor"""
    crc = 0
    for b in page:
        crc ^= b << 24
        for _ in range(8):
            crc = ((crc << 1) ^ 0x04c11db7) & 0xffffffff if crc & 0x80000000 else (crc << 1) & 0xffffffff
    return crc


def _stable_ogg(data: bytes) -> bytes:
    """libsndfile picks a random Ogg stream serial; give every page a fixed
    serial and recompute its checksum so the same audio always packs to the
    same bytes"""
    out = bytearray(data)
    p = 0
    while p < len(out):
        if out[p:p + 4] != b'OggS' or p + 27 > len(out):
            raise ValueError('unexpected Ogg page layout')
        nseg = out[p + 26]
        end = p + 27 + nseg + sum(out[p + 27:p + 27 + nseg])
        out[p + 14:p + 18] = struct.pack('<I', 0x544f4d31)
        out[p + 22:p + 26] = b'\0\0\0\0'
        out[p + 22:p + 26] = struct.pack('<I', _ogg_crc(bytes(out[p:end])))
        p = end
    return bytes(out)


def to_ogg(data: np.ndarray, compression: float = 0.9) -> bytes:
    """Vorbis at RATE mono; compression 0 (best quality) .. 1 (smallest)"""
    out = io.BytesIO()
    with soundfile.SoundFile(out, 'w', RATE, 1, 'VORBIS', format='OGG', compression_level=compression) as f:
        for i in range(0, len(data), OGG_CHUNK):
            f.write(data[i:i + OGG_CHUNK])
    return _stable_ogg(out.getvalue())
