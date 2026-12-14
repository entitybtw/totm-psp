"""Members of an Android package: a plain APK, or an XAPK / APKM bundle whose
nested APKs are the base APK (the one with assets/bin/Data) and its splits
(config.arm64_v8a.apk, ...)."""
from __future__ import annotations

import contextlib
import io
import zipfile

DATA_DIR = "assets/bin/Data/"


def _nested(z: zipfile.ZipFile):
    """The bundle's nested APKs as open zips, in archive order (read into
    memory: the members are deflated, so they cannot be seeked in place)."""
    for n in z.namelist():
        if n.endswith(".apk"):
            try:
                yield zipfile.ZipFile(io.BytesIO(z.read(n)))
            except zipfile.BadZipFile:
                continue


def _is_apk(z: zipfile.ZipFile) -> bool:
    return any(n == "AndroidManifest.xml" or n.startswith(DATA_DIR) for n in z.namelist())


@contextlib.contextmanager
def open_base(path: str):
    """The package's base APK as an open zip: the file itself for an APK, the
    nested APK holding assets/bin/Data for a bundle (else its first APK).
    Yields None when the file holds no APK at all."""
    with zipfile.ZipFile(path) as z:
        if _is_apk(z):
            yield z
            return
        first = None
        for apk in _nested(z):
            if any(n.startswith(DATA_DIR) for n in apk.namelist()):
                yield apk
                return
            first = first or apk
        yield first


def read_member(path: str, name: str) -> bytes | None:
    """A member of the package: from the file itself, else from the first
    nested APK that has it (a split for lib/<abi>/*.so). None when absent."""
    with zipfile.ZipFile(path) as z:
        if name in z.namelist():
            return z.read(name)
        for apk in _nested(z):
            if name in apk.namelist():
                return apk.read(name)
    return None
