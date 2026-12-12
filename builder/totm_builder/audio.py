"""Audio conversion without external programs: FMOD FSB banks (fmod_toolkit),
WAV/OGG (soundfile), resampling (soxr). Everything ends as mono at 22050 Hz."""
from __future__ import annotations

import io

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


# frames per write: libvorbis allocates a stack buffer as large as the first
# write (_preextrapolate_helper), so a whole music track in one call overflows
# an 8 MiB thread stack (the GUI builds on a QThread) and crashes the process
OGG_CHUNK = 16384


def to_ogg(data: np.ndarray, compression: float = 0.9) -> bytes:
    """Vorbis at RATE mono; compression 0 (best quality) .. 1 (smallest)"""
    out = io.BytesIO()
    with soundfile.SoundFile(out, 'w', RATE, 1, 'VORBIS', format='OGG', compression_level=compression) as f:
        for i in range(0, len(data), OGG_CHUNK):
            f.write(data[i:i + OGG_CHUNK])
    return out.getvalue()
