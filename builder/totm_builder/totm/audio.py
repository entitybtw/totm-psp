"""
totm/audio.py -- the package's original FMOD banks (AudioClip resources).
"""

from __future__ import annotations

import os
import re
import sys

try:
    import UnityPy
except ImportError:  # pragma: no cover
    sys.exit("UnityPy missing: pip install UnityPy")

from .unity import extract_unity

def audio_banks(path):
    """(clip name, FSB bank bytes) of every AudioClip with a streamed resource"""
    data = extract_unity(path)
    base = data if os.path.isdir(data) else os.path.dirname(data)
    env = UnityPy.load(data)
    for obj in env.objects:
        if obj.type.name != "AudioClip":
            continue
        clip = obj.read()
        resource = clip.m_Resource
        if not resource or not resource.m_Source or not resource.m_Size:
            continue
        source = os.path.join(base, os.path.basename(resource.m_Source))
        if not os.path.isfile(source):
            print(f"[!] missing audio resource: {source}", file=sys.stderr)
            continue
        with open(source, "rb") as f:
            f.seek(resource.m_Offset)
            blob = f.read(resource.m_Size)
        if len(blob) != resource.m_Size:
            raise SystemExit(f"truncated audio: {clip.m_Name}")
        yield re.sub(r"[^A-Za-z0-9_.-]", "_", clip.m_Name), obj.path_id, blob


def extract_audio_banks(path, out):
    """Extract named original FSB banks; no bundled or synthesized audio."""
    os.makedirs(out, exist_ok=True)
    count = 0
    for name, path_id, blob in audio_banks(path):
        with open(os.path.join(out, f"{name}_{path_id}.fsb"), "wb") as f:
            f.write(blob)
        count += 1
    print(f"[+] audio    : {count} original FMOD banks in {out}")
