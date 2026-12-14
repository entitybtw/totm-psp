#!/usr/bin/env python3
"""Read a Unity MonoBehaviour's serialized fields with the field types from
IL2CPP metadata (IL2CPP builds strip the type trees).

    PYTHONPATH=builder python3 -m totm_builder.il2cpp_serial <game.apk | il2cpp dir> <data.unity3d | assets file> Class [...]

Prints each MonoBehaviour whose script class is one of the given classes as
JSON.  Used by builder/totm_builder/economy.py.

Unity serialization rules applied (Unity 2019..2022, binary, little-endian):
* script fields follow the MonoBehaviour header (m_GameObject, m_Enabled,
  m_Script, m_Name), base classes' fields first, in declaration order;
* a field is serialized when it is an instance field, not [NonSerialized],
  not const/readonly, and public or marked [SerializeField];
* bool/byte/sbyte/char/short/ushort fields are aligned to 4 bytes after;
  int/uint/float 4 bytes, long/ulong/double 8; enums as int32;
* string: int32 length, UTF-8 bytes, align 4; arrays and List<T>: int32
  count, elements, align 4;
* UnityEngine.Object references: PPtr (int32 file id, int64 path id);
* Color/Vector2/3/4/Quaternion/Rect: floats; [Serializable] classes and
  structs: their fields inline.
The whole object must be consumed exactly, so a wrong rule shows up as an
error instead of silently shifted values.
"""
from __future__ import annotations

import json
import os
import struct
import sys

from . import il2cpp_consts as ic
from . import il2cpp_methods as im

FIELD_STATIC, FIELD_INITONLY, FIELD_LITERAL, FIELD_NOTSERIALIZED = 0x10, 0x20, 0x40, 0x80
FIELD_ACCESS, FIELD_PUBLIC = 0x7, 0x6
TYPE_SERIALIZABLE = 0x2000
UNITY_STRUCTS = {
    "Color": 4, "Vector2": 2, "Vector3": 3, "Vector4": 4, "Quaternion": 4, "Rect": 4,
    "Vector2Int": None, "Vector3Int": None, "Color32": None,
}


def _sx32(v):
    return v - (1 << 32) if v & 0x80000000 else v


def _compressed_u32(b, p):
    """IL2CPP's ReadCompressedUInt32: (value, next position)."""
    v = b[p]
    if v & 0x80 == 0:
        return v, p + 1
    if v & 0xC0 == 0x80:
        return (v & 0x3F) << 8 | b[p + 1], p + 2
    if v & 0xE0 == 0xC0:
        return (v & 0x1F) << 24 | b[p + 1] << 16 | b[p + 2] << 8 | b[p + 3], p + 4
    if v == 0xF0:
        return struct.unpack_from("<I", b, p + 1)[0], p + 5
    return (0xFFFFFFFE if v == 0xFE else 0xFFFFFFFF), p + 1


class Schema:
    def __init__(self, img: ic.Image):
        self.img = img
        md = img.md
        self.md = md
        meta = img.meta_b
        fo, fsize = img.sec("fields")
        self.fields = [struct.unpack_from("<iiI", meta, fo + 12 * k) for k in range(fsize // 12)]
        self.by_name = {}
        for i, t in enumerate(md.types):
            self.by_name.setdefault(t[0], []).append(i)
        self._serialize_field = self._attr_tokens("SerializeField")

    def _attr_tokens(self, attr_name):
        """Tokens (of any image) that carry the attribute class `attr_name`."""
        img, md, meta = self.img, self.md, self.img.meta_b
        if "attributeDataRange" in md.sections:
            return self._attr_tokens_v29(attr_name)
        ai_off, ai_size = img.sec("attributesInfo")
        at_off, _ = img.sec("attributeTypes")
        hit = set()
        for iname, _ts, _tc, ca_start, ca_count in md.images:
            for k in range(ca_start, ca_start + ca_count):
                token, start, count = struct.unpack_from("<Iii", meta, ai_off + 12 * k)
                for j in range(start, start + count):
                    tidx = struct.unpack_from("<i", meta, at_off + 4 * j)[0]
                    t = img.il2cpp_type(tidx)
                    if t and t[0] in (0x11, 0x12) and md.types[t[1]][0] == attr_name:
                        hit.add((iname, token))
        return hit

    def _attr_tokens_v29(self, attr_name):
        """v29+: attributeDataRange holds (token, start) per attributed item;
        each blob starts with a compressed attribute count followed by that
        many uint32 constructor method indices."""
        md, meta = self.md, self.img.meta_b
        r_off, r_size = md.sec("attributeDataRange")
        d_off, _ = md.sec("attributeData")
        hit = set()
        for iname, _ts, _tc, ca_start, ca_count in md.images:
            for k in range(ca_start, ca_start + ca_count):
                token, start = struct.unpack_from("<II", meta, r_off + 8 * k)
                p = d_off + start
                count, p = _compressed_u32(meta, p)
                for j in range(count):
                    ctor = struct.unpack_from("<I", meta, p + 4 * j)[0]
                    if ctor < len(md.methods) and md.types[md.methods[ctor][1]][0] == attr_name:
                        hit.add((iname, token))
        return hit

    def image_of(self, tdef):
        for iname, ts, tc, _a, _b in self.md.images:
            if ts <= tdef < ts + tc:
                return iname
        return None

    def full_name(self, tdef):
        name, ns = self.md.types[tdef][:2]
        return f"{ns}.{name}" if ns else name

    def parent(self, tdef):
        p = self.md.type_extra[tdef][0]
        if p < 0:
            return None
        t = self.img.il2cpp_type(p)
        if t is None:
            return None
        if t[0] in (0x11, 0x12):
            return t[1]
        if t[0] == 0x15:   # generic base: its generic definition
            return self.generic_def(t[1])[0]
        return None

    def is_a(self, tdef, full):
        while tdef is not None:
            if self.full_name(tdef) == full:
                return True
            tdef = self.parent(tdef)
        return False

    def generic_def(self, gc_va):
        """(typedef of the generic definition, [arg type va]) of an Il2CppGenericClass."""
        e = self.img.elf
        if self.md.ver < 27:          # v24: TypeDefinitionIndex typeDefinitionIndex
            tdef = _sx32(e.ptr(gc_va) & 0xFFFFFFFF)
            tdef = tdef if tdef >= 0 else None
        else:                         # v27: const Il2CppType* type
            code, data = self.img.type_at(e.ptr(gc_va))
            tdef = data if code in (0x11, 0x12) else None
        inst = e.ptr(gc_va + 8)       # context.class_inst
        argc = e.ptr(inst) & 0xFFFFFFFF
        argv = e.ptr(inst + 8)
        return tdef, [e.ptr(argv + 8 * i) for i in range(argc)]

    def serialized_fields(self, tdef):
        """[(name, type va)] of tdef and its bases, base first."""
        chain = []
        t = tdef
        while t is not None and self.full_name(t) not in ("UnityEngine.MonoBehaviour", "System.Object",
                                                          "UnityEngine.ScriptableObject", "System.ValueType"):
            chain.append(t)
            t = self.parent(t)
        out = []
        cnt, tptr = self.img.types()
        for t in reversed(chain):
            name, ns, _ms, _mc, fstart, fcount = self.md.types[t]
            iname = self.image_of(t)
            for f in range(fstart, fstart + fcount):
                nidx, tidx, token = self.fields[f]
                tva = self.img.elf.ptr(tptr + 8 * tidx)
                attrs = self.img.elf.u32(tva + 8) & 0xFFFF
                if attrs & (FIELD_STATIC | FIELD_LITERAL | FIELD_NOTSERIALIZED | FIELD_INITONLY):
                    continue
                public = attrs & FIELD_ACCESS == FIELD_PUBLIC
                if not public and (iname, token) not in self._serialize_field:
                    continue
                if not self.serializable(tva):
                    continue
                out.append((self.md.s(nidx), tva))
        return out

    def serializable(self, tva, depth=0):
        code, data = self.img.type_at(tva)
        if code in ic.ELEM or code == 0x0E:
            return True
        if code in (0x1D, 0x14):   # T[] (SZARRAY; ARRAY multi-dim is not serialized)
            return code == 0x1D and depth == 0 and self.serializable(data, depth + 1)
        if code == 0x15:
            tdef, args = self.generic_def(data)
            if tdef is not None and self.full_name(tdef) == "System.Collections.Generic.List`1":
                return depth == 0 and self.serializable(args[0], depth + 1)
            return False
        if code in (0x11, 0x12):
            fn = self.full_name(data)
            if self.is_a(data, "UnityEngine.Object"):
                return True
            if self.is_a(data, "System.Enum"):
                return True
            if fn.startswith("UnityEngine.") and fn[12:] in UNITY_STRUCTS:
                return True
            if fn.startswith("System.") or fn.startswith("UnityEngine."):
                return False
            return bool(self.md.type_extra[data][1] & TYPE_SERIALIZABLE)
        return False


class Reader:
    def __init__(self, schema: Schema, raw: bytes):
        self.s, self.b, self.p = schema, raw, 0

    def align(self):
        self.p = (self.p + 3) & ~3

    def take(self, fmt):
        v = struct.unpack_from(fmt, self.b, self.p)
        self.p += struct.calcsize(fmt)
        return v[0] if len(v) == 1 else v

    def string(self):
        n = self.take("<i")
        if not 0 <= n <= len(self.b) - self.p:
            raise ValueError(f"bad string length {n} at {self.p - 4}")
        v = self.b[self.p:self.p + n].decode("utf-8", "replace")
        self.p += n
        self.align()
        return v

    def pptr(self):
        fid, pid = self.take("<iq")
        return {"file": fid, "path_id": pid}

    def value(self, tva, top=True):
        s, img = self.s, self.s.img
        code, data = img.type_at(tva)
        if code in ic.ELEM:
            name, fmt, size = ic.ELEM[code]
            v = self.take(fmt)
            if size < 4:
                self.align()
            return v
        if code == 0x0E:
            return self.string()
        if code == 0x1D:
            return self.array(data)
        if code == 0x15:
            _tdef, args = s.generic_def(data)
            return self.array(args[0])
        fn = s.full_name(data)
        if s.is_a(data, "UnityEngine.Object"):
            return self.pptr()
        if s.is_a(data, "System.Enum"):
            return self.take("<i")
        if fn.startswith("UnityEngine.") and UNITY_STRUCTS.get(fn[12:]):
            return list(self.take("<" + "f" * UNITY_STRUCTS[fn[12:]]))
        return self.obj(data)

    def array(self, elem_tva):
        n = self.take("<i")
        if not 0 <= n <= len(self.b):
            raise ValueError(f"bad array count {n} at {self.p - 4}")
        code, _ = self.s.img.type_at(elem_tva)
        if code in ic.ELEM and ic.ELEM[code][2] < 4:
            fmt = "<" + ic.ELEM[code][1][1] * n
            v = list(struct.unpack_from(fmt, self.b, self.p))
            self.p += ic.ELEM[code][2] * n
        else:
            v = [self.value(elem_tva, top=False) for _ in range(n)]
        self.align()
        return v

    def obj(self, tdef):
        return {name: self.value(tva) for name, tva in self.s.serialized_fields(tdef)}


def read_monobehaviour(schema: Schema, raw: bytes, cls: str):
    tdefs = [t for t in schema.by_name.get(cls, []) if schema.is_a(t, "UnityEngine.Object")]
    if len(tdefs) != 1:
        raise SystemExit(f"class {cls}: {len(tdefs)} candidates")
    r = Reader(schema, raw)
    r.pptr()                 # m_GameObject
    r.take("<B"), r.align()  # m_Enabled
    r.pptr()                 # m_Script
    name = r.string()        # m_Name
    data = r.obj(tdefs[0])
    if r.p != len(raw):
        raise ValueError(f"{cls}: read {r.p} of {len(raw)} bytes")
    return name, data


def find_monobehaviours(bundle: str, classes):
    """{class: [(path_id, raw, object)]} for MonoBehaviours whose script is in
    classes; the UnityPy object resolves the PPtrs read from raw (pptr_target)."""
    import UnityPy
    env = UnityPy.load(bundle)
    out = {}
    for o in env.objects:
        if o.type.name != "MonoBehaviour":
            continue
        try:
            mb = o.read(check_read=False)
            name = mb.m_Script.read().m_ClassName
        except Exception:
            continue
        if name in classes:
            out.setdefault(name, []).append((o.path_id, o.get_raw_data(), o))
    return out


def _find_file(files, want):
    """the serialized file named `want` among `files`, looking inside bundles too"""
    for k, g in files.items():
        if not isinstance(k, str):
            continue
        if os.path.basename(k).lower() == want:
            return g
        inner = getattr(g, "files", None)
        if isinstance(inner, dict):
            hit = _find_file(inner, want)
            if hit is not None:
                return hit
    return None


def pptr_target(owner, p):
    """The UnityPy object a PPtr {"file", "path_id"} read from owner's data
    points to (file 0: owner's own file, n: its n-th external), or None."""
    if not isinstance(p, dict) or not p.get("path_id"):
        return None
    f = owner.assets_file
    if p["file"]:
        if p["file"] > len(f.externals):
            return None
        want = os.path.basename(f.externals[p["file"] - 1].path).lower()
        f = _find_file(f.environment.files, want)
        if f is None or not hasattr(f, "objects"):
            return None
    return f.objects.get(p["path_id"])


def main(argv):
    if len(argv) < 4:
        print(__doc__)
        return 2
    meta, lib = im.load_pair(argv[1])
    schema = Schema(ic.Image(meta, lib))
    found = find_monobehaviours(argv[2], set(argv[3:]))
    for cls, objs in found.items():
        for pid, raw, _ in objs:
            name, data = read_monobehaviour(schema, raw, cls)
            print(json.dumps({"class": cls, "path_id": pid, "name": name, "data": data}, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
