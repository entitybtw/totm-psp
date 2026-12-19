"""Developer tools run as `python -m totm_builder <tool> [ARGS]`.

Kept free of the CLI's dependencies (rich, Qt): the Makefile runs `economy`
with the system python3 for the host tests.  Each tool's main(argv) gets
argv[0] = the command and parses the rest itself; no ARGS prints its usage.
"""
from __future__ import annotations

import importlib

# command -> (module, help)
TOOLS = {
    'extract': ('totm.extract', 'unpack a package into a data folder (pak, previews, audio, levels)'),
    'economy': ('totm.economy', 'the economy data as JSON, C or the packed entry'),
    'color-data': ('color.extract', 'the Color data container (COLOR.DAT)'),
    'levels': ('totm.level_versions', 'level format report of a package'),
    'manifest': ('apk_manifest', 'package name and version of an APK / XAPK'),
    'il2cpp-enums': ('il2cpp.enums', "an enum's names and values from the package metadata"),
    'il2cpp-methods': ('il2cpp.methods', 'method names -> entry addresses'),
    'il2cpp-consts': ('il2cpp.consts', 'constants returned by simple package routines'),
    'il2cpp-serial': ('il2cpp.serial', "a MonoBehaviour's serialized fields as JSON"),
}


def run(name: str, args: list[str]) -> int:
    mod = importlib.import_module(f'.{TOOLS[name][0]}', __package__)
    return mod.main([f'totm-builder {name}', *args])
