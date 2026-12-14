#!/usr/bin/env python3
"""Package name and version of an APK / XAPK (binary AndroidManifest.xml).

    PYTHONPATH=builder python3 -m totm_builder.apk_manifest <game.apk | game.xapk>

For an XAPK the base APK (the one holding assets/bin/Data) is read; an XAPK's
own manifest.json is used first when present.
"""
from __future__ import annotations

import io
import json
import struct
import sys
import zipfile


def _strings(b: bytes, at: int):
    _t, hsz, _sz = struct.unpack_from("<HHI", b, at)
    count, _styles, flags, start, _sstart = struct.unpack_from("<IIIII", b, at + 8)
    utf8 = flags & 0x100
    offs = struct.unpack_from(f"<{count}I", b, at + hsz)
    out = []
    for o in offs:
        p = at + start + o
        if utf8:
            n = b[p]; p += 2 if n & 0x80 else 1        # length in chars
            n = b[p]
            if n & 0x80:
                n = ((n & 0x7F) << 8) | b[p + 1]; p += 2
            else:
                p += 1
            out.append(b[p:p + n].decode("utf-8", "replace"))
        else:
            n = struct.unpack_from("<H", b, p)[0]; p += 2
            if n & 0x8000:
                n = ((n & 0x7FFF) << 16) | struct.unpack_from("<H", b, p)[0]; p += 2
            out.append(b[p:p + 2 * n].decode("utf-16le", "replace"))
    return out


def parse_axml(b: bytes) -> dict:
    """Attributes of the <manifest> element: package, versionName, versionCode."""
    t, hsz, size = struct.unpack_from("<HHI", b, 0)
    if t != 0x0003:
        raise ValueError("not a binary XML file")
    at, strs = hsz, []
    while at < min(size, len(b)):
        ct, chs, csz = struct.unpack_from("<HHI", b, at)
        if ct == 0x0001:
            strs = _strings(b, at)
        elif ct == 0x0102:
            name = struct.unpack_from("<i", b, at + 20)[0]
            astart, asize, acount = struct.unpack_from("<HHH", b, at + 24)
            if strs[name] == "manifest":
                out = {}
                for k in range(acount):
                    a = at + 16 + astart + k * asize
                    _ns, an, raw, _vs, _r, vt, data = struct.unpack_from("<iiiHBBI", b, a)
                    key = strs[an]
                    if raw >= 0:
                        out[key] = strs[raw]
                    elif vt in (0x10, 0x11):
                        out[key] = data
                return out
        if csz <= 0:
            break
        at += csz
    return {}


def _base_apk(z: zipfile.ZipFile):
    if "AndroidManifest.xml" in z.namelist():
        return z
    best = None
    for n in z.namelist():
        if n.endswith(".apk"):
            iz = zipfile.ZipFile(io.BytesIO(z.read(n)))
            if any("assets/bin/Data/" in x for x in iz.namelist()):
                return iz
            best = best or iz
    return best


def package_info(path: str) -> dict:
    """{'package', 'versionName', 'versionCode'} (missing keys when unknown)."""
    with zipfile.ZipFile(path) as z:
        if "manifest.json" in z.namelist():
            try:
                m = json.loads(z.read("manifest.json"))
                return {"package": m.get("package_name"), "versionName": m.get("version_name"),
                        "versionCode": m.get("version_code")}
            except ValueError:
                pass
        apk = _base_apk(z)
        if apk is None:
            return {}
        info = parse_axml(apk.read("AndroidManifest.xml"))
    return {k: info[k] for k in ("package", "versionName", "versionCode") if k in info}


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(2)
    print(json.dumps(package_info(sys.argv[1])))
