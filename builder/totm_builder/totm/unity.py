"""
totm/unity.py -- the package's Unity data: find it in an APK, XAPK or folder
and hand UnityPy a path it can load.
"""

from __future__ import annotations

import atexit
import os
import re
import shutil
import sys
import tempfile
import zipfile

from ..package import DATA_DIR, open_base

try:
    import UnityPy
except ImportError:  # pragma: no cover
    sys.exit("UnityPy missing: pip install UnityPy")

# --------------------------------------------------------------------------
# input resolution
# --------------------------------------------------------------------------


def _data_members(names):
    """The serialized-data members of one APK: the packed data.unity3d bundle
    (newer Unity builds) or the loose top-level files of assets/bin/Data
    (older builds: level0, sharedassets*.assets(.splitN), *.resource, ...)."""
    packed = [n for n in names if n.endswith(DATA_DIR + "data.unity3d")]
    if packed:
        return packed
    loose = []
    for n in names:
        i = n.find(DATA_DIR)
        rest = n[i + len(DATA_DIR):] if i >= 0 else ""
        if rest and "/" not in rest:
            loose.append(n)
    has_manager = any(re.search(r"/(globalgamemanagers|mainData)(\.assets)?(\.split0)?$", n)
                      for n in loose)
    return loose if has_manager else []


def extract_unity(path: str) -> str:
    """A path UnityPy.load accepts for the package's serialized data: the
    data.unity3d file, or a directory of the loose Data files. Either way the
    *.resource / *.resS streams sit next to it (AudioClip / texture data)."""
    if os.path.isdir(path):
        for candidate in (os.path.join(path, "assets", "bin", "Data", "data.unity3d"),
                          os.path.join(path, "data.unity3d")):
            if os.path.isfile(candidate):
                return candidate
        for base in (os.path.join(path, "assets", "bin", "Data"), path):
            if os.path.isdir(base) and _data_members(
                    DATA_DIR + f for f in os.listdir(base)
                    if os.path.isfile(os.path.join(base, f))):
                return base
        raise SystemExit(f"no Unity data inside directory: {path}")
    if not zipfile.is_zipfile(path):
        raise SystemExit(f"not a zip/apk: {path}")
    work = tempfile.mkdtemp(prefix="totm_data_")
    atexit.register(shutil.rmtree, work, True)
    with open_base(path) as z:
        names = z.namelist() if z is not None else []
        members = _data_members(names)
        if not members:
            raise SystemExit(f"no Unity data inside {path}")
        if members[0].endswith("data.unity3d"):
            # the bundle's streamed resources are siblings of data.unity3d
            members += [n for n in names if n.startswith(members[0][:-len("data.unity3d")])
                        and "/" not in n[len(members[0]) - len("data.unity3d"):]
                        and n.endswith((".resource", ".resS"))]
        for n in members:
            z.extract(n, work)
    first = os.path.join(work, members[0])
    return first if first.endswith("data.unity3d") else os.path.dirname(first)


def text_assets(path: str) -> dict:
    """{name: bytes} of every TextAsset in the package (first of a name wins)."""
    return env_text_assets(UnityPy.load(extract_unity(path)))


def env_text_assets(env) -> dict:
    """text_assets() of an already loaded UnityPy environment."""
    text = {}
    for o in env.objects:
        if o.type.name != "TextAsset":
            continue
        try:
            d = o.read()
        except Exception:
            continue
        b = d.m_Script
        if isinstance(b, str):
            b = b.encode("utf-8", "surrogateescape")
        text.setdefault(d.m_Name, b)
    return text
