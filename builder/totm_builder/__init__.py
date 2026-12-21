"""Tomb of the Mask PSP builder: turns the user's own copies of the game into
a complete EBOOT.PBP for the PSP engine."""

__version__ = '0.2.0'

import os as _os


def data_path(name: str) -> str:
    """Path of a data file shipped next to the package's Python modules
    (the strings JSON files)."""
    return _os.path.join(_os.path.dirname(_os.path.abspath(__file__)), name)
