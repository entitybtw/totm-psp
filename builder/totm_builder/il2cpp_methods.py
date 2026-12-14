#!/usr/bin/env python3
"""Map IL2CPP method names to entry addresses in an ARM64 libil2cpp.so.

    PYTHONPATH=builder python3 -m totm_builder.il2cpp_methods <game.apk | dir> [Class[.method] ...]

Prints `0xADDR Class.method` lines (all of Assembly-CSharp when no filter).
The APK may also be an XAPK (nested split APKs are searched).  A directory
must hold global-metadata.dat and libil2cpp.so.

How:
* global-metadata.dat (v24.1..v29, v31): images -> type definitions -> methods.
  Record sizes per version are in _LAYOUTS (type 100/92/88 bytes for
  v24.1 / v24.2-26 / v27+, method 52 or 32); the v24 sub-version is told
  apart by those sizes, checked against the images' type counts.
* libil2cpp.so: the Il2CppCodeGenModule of an image is the relocated record
  whose first pointer is the image's name string ("Assembly-CSharp.dll");
  the method pointer table follows (count at +8, table at +16).  Pointers in
  an Android .so are R_AARCH64_RELATIVE relocations: their values are the
  relocation addends, not the file bytes.
* A method's address is methodPointers[(token & 0xFFFFFF) - 1] of its
  image's module (0 = no code, e.g. abstract or generic-only).  Before
  v24.2 there are no modules: CodeRegistration.methodPointers[methodIndex].

Checked on Tomb of the Mask 1.15.1 (metadata v27), 1.2.28 (v24.1) and Color 1.10.57 (v31).  Addresses are ELF virtual
addresses (image base 0).
"""
from __future__ import annotations

import io
import os
import struct
import sys
import zipfile

META = "assets/bin/Data/Managed/Metadata/global-metadata.dat"
LIB = "lib/arm64-v8a/libil2cpp.so"
R_AARCH64_RELATIVE = 1027


def _find_member(z: zipfile.ZipFile, want: str):
    if want in z.namelist():
        return z.read(want)
    for n in z.namelist():
        if n.endswith(".apk"):
            with zipfile.ZipFile(io.BytesIO(z.read(n))) as iz:
                b = _find_member(iz, want)
                if b is not None:
                    return b
    return None


def load_pair(path: str):
    """(metadata bytes, libil2cpp.so bytes) from an APK/XAPK or a directory."""
    if os.path.isdir(path):
        with open(os.path.join(path, "global-metadata.dat"), "rb") as f:
            meta = f.read()
        with open(os.path.join(path, "libil2cpp.so"), "rb") as f:
            lib = f.read()
        return meta, lib
    with zipfile.ZipFile(path) as z:
        meta, lib = _find_member(z, META), _find_member(z, LIB)
    if meta is None or lib is None:
        raise SystemExit(f"{path}: needs {META} and {LIB}")
    return meta, lib


class Elf:
    """Just enough of an ELF64 little-endian shared object."""

    def __init__(self, b: bytes):
        if b[:4] != b"\x7fELF" or b[4] != 2 or struct.unpack_from("<H", b, 18)[0] != 183:
            raise SystemExit("libil2cpp.so is not an ARM64 ELF64")
        self.b = b
        phoff = struct.unpack_from("<Q", b, 32)[0]
        phnum = struct.unpack_from("<H", b, 56)[0]
        self.loads = []
        dyn = None
        for i in range(phnum):
            t, _fl, off, va, _pa, fs, _ms, _al = struct.unpack_from("<IIQQQQQQ", b, phoff + 56 * i)
            if t == 1:
                self.loads.append((va, off, fs))
            elif t == 2:
                dyn = (off, fs)
        self.rel = {}
        if dyn:
            d = {}
            for i in range(0, dyn[1], 16):
                tag, val = struct.unpack_from("<qQ", b, dyn[0] + i)
                if tag == 0:
                    break
                d[tag] = val
            if 7 in d:   # DT_RELA, DT_RELASZ
                o = self.off(d[7])
                for i in range(0, d[8], 24):
                    r_off, info, add = struct.unpack_from("<QQq", b, o + i)
                    if info & 0xFFFFFFFF == R_AARCH64_RELATIVE:
                        self.rel[r_off] = add
            if 0x24 in d:   # DT_RELR (packed relative): values are in the file
                o, n = self.off(d[0x24]), d[0x23]
                where = 0
                for i in range(0, n, 8):
                    e = struct.unpack_from("<Q", b, o + i)[0]
                    if e & 1 == 0:
                        self.rel[e] = struct.unpack_from("<q", b, self.off(e))[0]
                        where = e + 8
                    else:
                        for k in range(63):
                            if e >> (k + 1) & 1:
                                a = where + 8 * k
                                self.rel[a] = struct.unpack_from("<q", b, self.off(a))[0]
                        where += 63 * 8

    def off(self, va: int) -> int:
        for lva, off, fs in self.loads:
            if lva <= va < lva + fs:
                return off + va - lva
        raise ValueError(f"vaddr {va:#x} not in the file")

    def ptr(self, va: int) -> int:
        if va in self.rel:
            return self.rel[va]
        return struct.unpack_from("<Q", self.b, self.off(va))[0]

    def u32(self, va: int) -> int:
        return struct.unpack_from("<I", self.b, self.off(va))[0]

    def va_of_off(self, off: int) -> int:
        for lva, loff, fs in self.loads:
            if loff <= off < loff + fs:
                return lva + off - loff
        raise ValueError


# Header sections after typeDefinitions (index 19); the first 20 are shared.
_SECTIONS = ("stringLiteral", "stringLiteralData", "string", "events", "properties",
             "methods", "parameterDefaultValues", "fieldDefaultValues",
             "fieldAndParameterDefaultValueData", "fieldMarshaledSizes", "parameters",
             "fields", "genericParameters", "genericParameterConstraints",
             "genericContainers", "nestedTypes", "interfaces", "vtableMethods",
             "interfaceOffsets", "typeDefinitions")
_TAIL_V24_1 = ("rgctxEntries", "images", "assemblies", "metadataUsageLists",
               "metadataUsagePairs", "fieldRefs", "referencedAssemblies",
               "attributesInfo", "attributeTypes")
_TAIL_V24_2 = _TAIL_V24_1[1:]
_TAIL_V27 = ("images", "assemblies", "fieldRefs", "referencedAssemblies",
             "attributesInfo", "attributeTypes")
_TAIL_V29 = ("images", "assemblies", "fieldRefs", "referencedAssemblies",
             "attributeData", "attributeDataRange")
# (sub-version, header versions, type record, method record, header tail,
# parentIndex and genericContainerIndex positions among the type record's
# leading ints, methodIndex/token/parameterCount byte offsets in the method
# record).  v29 replaced attributesInfo/attributeTypes by the attributeData
# blob; v31 added returnParameterToken to the method record.
_LAYOUTS = (
    ("31", (31,), 88, 36, _TAIL_V29, 4, 6, None, 24, 34),
    ("29", (29,), 88, 32, _TAIL_V29, 4, 6, None, 20, 30),
    ("27", (27, 28), 88, 32, _TAIL_V27, 4, 6, None, 20, 30),
    ("24.2-26", (24, 25, 26), 92, 32, _TAIL_V24_2, 5, 7, None, 20, 30),
    ("24.1", (24,), 100, 52, _TAIL_V24_1, 5, 9, 20, 40, 50),
)


class Metadata:
    def __init__(self, b: bytes):
        magic, ver = struct.unpack_from("<Ii", b, 0)
        if magic != 0xFAB11BAF:
            raise SystemExit("not a global-metadata.dat")
        if not any(ver in lay[1] for lay in _LAYOUTS):
            raise SystemExit(f"metadata v{ver}: method lookup supports v24.1..v29, v31")
        self.b, self.ver = b, ver
        p = struct.unpack_from("<60i", b, 8)
        raw = lambda k: (p[2 * k], p[2 * k + 1])
        t_size, m_size = raw(19)[1], raw(5)[1]
        # v24 sub-versions share the header version: tell them apart by the
        # record sizes, confirmed by the images covering every type definition.
        for lay in _LAYOUTS:
            sub, vers, tsz, msz, tail = lay[:5]
            if ver not in vers or t_size % tsz or m_size % msz:
                continue
            names = _SECTIONS + tail
            secs = {n: raw(k) for k, n in enumerate(names)}
            i_off, i_size = secs["images"]
            covered = sum(struct.unpack_from("<i", b, i_off + 40 * k + 12)[0]
                          for k in range(i_size // 40))
            if i_size % 40 == 0 and covered == t_size // tsz:
                break
        else:
            raise SystemExit(f"metadata v{ver}: unknown record layout "
                             f"(types {t_size} B, methods {m_size} B)")
        self.sub = sub
        self.sections = secs
        _s, _v, tsz, msz, _t, parent_at, gc_at, mi_at, tok_at, pc_at = lay
        self.str_off = self.sec("string")[0]
        t_off, t_size = self.sec("typeDefinitions")
        self.types = []
        self.type_extra = []
        for k in range(t_size // tsz):
            r = t_off + tsz * k
            ints = struct.unpack_from(f"<{gc_at + 10}i", b, r)
            field_start, method_start = ints[gc_at + 2], ints[gc_at + 3]
            mcount, _pc, fcount = struct.unpack_from("<HHH", b, r + 4 * (gc_at + 10))
            self.types.append((self.s(ints[0]), self.s(ints[1]), method_start, mcount,
                               field_start, fcount))
            # parentIndex (an Il2CppType index), flags, the type token
            self.type_extra.append((ints[parent_at], ints[gc_at + 1],
                                    struct.unpack_from("<I", b, r + tsz - 4)[0]))
        m_off, m_size = self.sec("methods")
        self.methods = []
        # methodIndex into CodeRegistration.methodPointers (before v24.2; -1 after)
        self.method_index = []
        for k in range(m_size // msz):
            r = m_off + msz * k
            name, decl = struct.unpack_from("<ii", b, r)
            token = struct.unpack_from("<I", b, r + tok_at)[0]
            pcount = struct.unpack_from("<H", b, r + pc_at)[0]
            self.methods.append((self.s(name), decl, token, pcount))
            self.method_index.append(struct.unpack_from("<i", b, r + mi_at)[0]
                                     if mi_at is not None else -1)
        i_off, i_size = self.sec("images")
        self.images = []
        for k in range(i_size // 40):
            name, _asm, tstart, tcount = struct.unpack_from("<iiii", b, i_off + 40 * k)
            ca_start, ca_count = struct.unpack_from("<ii", b, i_off + 40 * k + 32)
            self.images.append((self.s(name), tstart, tcount, ca_start, ca_count))

    def sec(self, name: str):
        """(offset, size) of a header section by its Il2CppGlobalMetadataHeader name."""
        return self.sections[name]

    def s(self, idx: int) -> str:
        a = self.str_off + idx
        return self.b[a:self.b.index(b"\0", a)].decode("utf-8", "replace")


def _module_table(md, elf, lib, image):
    """(count, table va) of the image's Il2CppCodeGenModule.methodPointers (v24.2+)."""
    key = image.encode() + b"\0"
    at = lib.find(b"\0" + key)
    names_va = set()
    while at >= 0:
        try:
            names_va.add(elf.va_of_off(at + 1))
        except ValueError:
            pass
        at = lib.find(b"\0" + key, at + 1)
    for mo in (o for o, a in elf.rel.items() if a in names_va):
        count = elf.u32(mo + 8)
        if count and mo + 16 in elf.rel:
            return count, elf.rel[mo + 16]
    raise SystemExit(f"no Il2CppCodeGenModule for {image}")


def _global_table(md, elf):
    """(count, table va) of CodeRegistration.methodPointers (before v24.2):
    the relocated pointer preceded by methodPointersCount = max methodIndex + 1."""
    n = max(md.method_index) + 1
    hits = []
    for o in elf.rel:
        try:
            if elf.ptr(o - 8) == n:
                hits.append(o)
        except ValueError:
            pass
    if len(hits) != 1:
        raise SystemExit(f"CodeRegistration.methodPointers: {len(hits)} candidates")
    return n, elf.rel[hits[0]]


def method_table(meta: bytes, lib: bytes, image: str = "Assembly-CSharp.dll"):
    """{'Namespace.Class.method' (no namespace if empty): [(addr, params)]}."""
    md, elf = Metadata(meta), Elf(lib)
    img = next((i for i in md.images if i[0] == image), None)
    if img is None:
        raise SystemExit(f"image {image} not in the metadata")
    per_image = md.sub != "24.1"
    count, table = _module_table(md, elf, lib, image) if per_image else _global_table(md, elf)
    out = {}
    for t in range(img[1], img[1] + img[2]):
        tname, ns, mstart, mcount, _fs, _fc = md.types[t]
        full = f"{ns}.{tname}" if ns else tname
        for m in range(mstart, mstart + mcount):
            name, _decl, token, pcount = md.methods[m]
            # slot 0 of a module table is rid 1; the global table is 0-based
            slot = (token & 0xFFFFFF) - 1 if per_image else md.method_index[m]
            addr = elf.ptr(table + 8 * slot) if 0 <= slot < count else 0
            out.setdefault(f"{full}.{name}", []).append((addr, pcount))
    return out


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    meta, lib = load_pair(argv[1])
    tab = method_table(meta, lib)
    want = argv[2:]
    for k in sorted(tab):
        if want and not any(k == w or k.startswith(w + ".") for w in want):
            continue
        for addr, pc in tab[k]:
            print(f"{addr:#x} {k}({pc})")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
