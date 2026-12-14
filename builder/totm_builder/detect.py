"""Find and identify the game files in a folder."""
from __future__ import annotations

import dataclasses
import os
import zipfile

from . import apk_manifest

TOM = 'com.playgendary.tom'
COLOR = 'com.playgendary.tombpaint'


@dataclasses.dataclass
class Found:
    path: str
    kind: str          # 'apk'
    ok: bool           # usable for the build
    note: str          # what it is, for the user
    version: tuple = ()
    game: str = 'totm'  # 'totm' or 'color' (GAMES)

# the only game versions the builder handles: {package: (game, versionName)};
# others are listed but not picked (docs/research/apk-versions.md)
SUPPORTED = {TOM: ('totm', '1.15.1'), 'com.happymagenta.fromcore': ('totm', '1.2.28'),
             COLOR: ('color', '1.10.57')}
GAMES = {'totm': 'Tomb of the Mask', 'color': 'Tomb of the Mask: Color'}


def identify(path: str) -> Found | None:
    low = path.lower()
    if not os.path.isfile(path) or not zipfile.is_zipfile(path):
        return None
    if low.endswith(('.apk', '.xapk', '.apkm')):
        try:
            info = apk_manifest.package_info(path)
        except Exception:  # noqa: BLE001 (any damaged archive: just not usable)
            return Found(path, 'apk', False, 'unreadable Android package')
        pkg, ver = info.get('package'), info.get('versionName', '?')
        if pkg in SUPPORTED:
            game, want = SUPPORTED[pkg]
            v = tuple(int(x) for x in ver.split('.') if x.isdigit())
            if ver != want:
                return Found(path, 'apk', False, f'{GAMES[game]} {ver} (not supported: only '
                             + ' and '.join(sorted(w for g, w in SUPPORTED.values() if g == game)) + ')', v, game)
            return Found(path, 'apk', True, f'{GAMES[game]} {ver}', v, game)
        return Found(path, 'apk', False, f'another app ({pkg or "unknown"})')
    return None


def scan(folder: str) -> list[Found]:
    out = []
    try:
        names = sorted(os.listdir(folder))
    except OSError:
        return out
    for n in names:
        if n.lower().endswith(('.apk', '.xapk', '.apkm')):
            f = identify(os.path.join(folder, n))
            if f:
                out.append(f)
    return out


def best(found: list[Found], kind: str, game: str = 'totm') -> Found | None:
    usable = [f for f in found if f.kind == kind and f.ok and f.game == game]
    if not usable:
        return None
    return max(usable, key=lambda f: f.version)   # the newest version
