#!/usr/bin/env python3
"""Read the constants and constant arrays that IL2CPP methods return.

    PYTHONPATH=builder python3 -m totm_builder.il2cpp_consts <game.apk | dir> Class[.method] ...

For each matching method with code, prints what a small ARM64 evaluator
finds in it:

    const <value>                 `mov w0, #n` / `fmov s0, #f` / literal load
                                  followed by `ret` (also `csel` between two
                                  constants: printed as `choice a b`);
                                  `const?` / `choice?` when a conditional
                                  branch came first (only the fall-through
                                  path was followed: not a proven constant)
    array <elem> [v0, v1, ...]    each `new T[n]` filled by
                                  RuntimeHelpers.InitializeArray(arr, field):
                                  the field's RVA data from the metadata

It is not a read: it follows a method's straight-line code from its
start, tracks registers set by adrp/add/ldr/mov/orr/fmov, and records the
calls it understands.  Anything else is reported as `?`.

Metadata usages (v27): a code slot points at a word holding
(usage << 29) | (index << 1) | 1; before v27 the slot's variable is listed
in MetadataRegistration.metadataUsages and metadataUsagePairs give
(usage << 29) | index.  Usage 1 = TypeInfo (index = Il2CppType),
4 = FieldInfo (index = fieldRefs entry {Il2CppType, field within the type}).
Il2CppType records come from Il2CppMetadataRegistration.types, found as the
relocated record whose fieldOffsetsCount and typeDefinitionsSizesCount both
equal the number of type definitions.

Checked on Tomb of the Mask 1.15.1 (metadata v27) and 1.2.28 (v24.1).
"""
from __future__ import annotations

import struct
import sys

from . import il2cpp_methods as im

# Il2CppTypeEnum element types
ELEM = {0x02: ("bool", "<?", 1), 0x03: ("char", "<H", 2), 0x04: ("i8", "<b", 1), 0x05: ("u8", "<B", 1),
        0x06: ("i16", "<h", 2), 0x07: ("u16", "<H", 2), 0x08: ("i32", "<i", 4), 0x09: ("u32", "<I", 4),
        0x0A: ("i64", "<q", 8), 0x0B: ("u64", "<Q", 8), 0x0C: ("f32", "<f", 4), 0x0D: ("f64", "<d", 8)}


def _sx(v, bits):
    return v - (1 << bits) if v >> (bits - 1) & 1 else v


def _ror(v, r, w):
    return ((v >> r) | (v << (w - r))) & ((1 << w) - 1) if r else v


def _bitmask(n, immr, imms, w):
    """DecodeBitMasks for logical immediates."""
    length = (n << 6 | (~imms & 0x3F)).bit_length() - 1
    if length < 1:
        return None
    esize = 1 << length
    levels = esize - 1
    s, r = imms & levels, immr & levels
    if s == levels:
        return None
    welem = (1 << (s + 1)) - 1
    pat = _ror(welem, r, esize)
    out = 0
    for i in range(0, w, esize):
        out |= pat << i
    return out


def _fimm8(imm8):
    """VFPExpandImm for a single: (-1)^s * (16 + frac) / 16 * 2^e, e in -3..4."""
    b6, e3 = (imm8 >> 6) & 1, (imm8 >> 4) & 3
    expo = e3 - 3 if b6 else e3 + 1
    return (-1.0 if imm8 >> 7 else 1.0) * (16 + (imm8 & 15)) / 16.0 * 2.0 ** expo


class Sym:
    """A value known only symbolically (a metadata usage, a new array...)."""

    def __init__(self, kind, val):
        self.kind, self.val = kind, val

    def __repr__(self):
        return f"<{self.kind} {self.val}>"


class Image:
    def __init__(self, meta: bytes, lib: bytes):
        self.meta_b, self.lib = meta, lib
        self.md = im.Metadata(meta)
        self.elf = im.Elf(lib)
        self.tab = im.method_table(meta, lib)
        cor = im.method_table(meta, lib, "mscorlib.dll")
        self.init_array = {a for a, pc in cor.get("System.Runtime.CompilerServices.RuntimeHelpers.InitializeArray", [])
                           if pc == 2}
        self.sec = self.md.sec
        self._types = None
        self._usages = None
        self.defaults = {}
        off, size = self.sec("fieldDefaultValues")
        for k in range(size // 12):
            fi, _ti, di = struct.unpack_from("<iii", meta, off + 12 * k)
            self.defaults[fi] = di

    # -- Il2CppMetadataRegistration.types
    def types(self):
        if self._types is None:
            n = len(self.md.types)
            e = self.elf
            for o in sorted(e.rel):
                if o - 8 in e.rel or o + 8 in e.rel or o + 16 not in e.rel:
                    continue
                try:
                    if e.ptr(o - 8) == n and e.ptr(o + 8) == n and o + 16 in e.rel:
                        cnt, ptr = e.ptr(o - 40), e.rel.get(o - 32)
                        if ptr and 0 < cnt < 10_000_000:
                            self._types = (cnt, ptr)
                            self._reg_fields = o   # &fieldOffsets
                            break
                except ValueError:
                    pass
            if self._types is None:
                raise SystemExit("Il2CppMetadataRegistration not found")
        return self._types

    def il2cpp_type(self, idx):
        """(type enum, data) of Il2CppType idx."""
        cnt, ptr = self.types()
        if not 0 <= idx < cnt:
            return None
        t = self.elf.ptr(ptr + 8 * idx)
        return self.type_at(t)

    def type_at(self, va):
        data = self.elf.ptr(va)
        bits = self.elf.u32(va + 8)
        return (bits >> 16) & 0xFF, data

    def _v24_usages(self):
        """{usage variable va: encoded source} before v27: the variables are
        MetadataRegistration.metadataUsages[dest] (after typeDefinitionsSizes)
        and metadataUsagePairs map dest -> (usage << 29) | index."""
        if self._usages is None:
            self.types()
            e, o = self.elf, self._reg_fields
            cnt, tab = e.ptr(o + 24), e.rel.get(o + 32)
            if not tab or not 0 < cnt < 10_000_000:
                raise SystemExit("MetadataRegistration.metadataUsages not found")
            off, size = self.sec("metadataUsagePairs")
            pairs = [struct.unpack_from("<II", self.meta_b, off + 8 * k) for k in range(size // 8)]
            # metadataUsagesCount can be smaller than the destinations the
            # pairs use (1.2.28: 15459 vs 16646; the string literals sit past
            # it), so the table is read as far as the pairs reach.
            self._usages = {}
            for dest, enc in pairs:
                try:
                    self._usages[e.ptr(tab + 8 * dest)] = enc
                except ValueError:
                    pass
        return self._usages

    def usage(self, slot_va):
        """Decode the metadata usage a code slot points at: (usage, index)."""
        try:
            var = self.elf.ptr(slot_va)
            if self.md.ver < 27:
                w = self._v24_usages().get(var)
                return None if w is None else (w >> 29, w & 0x1FFFFFFF)
            w = self.elf.ptr(var)
        except ValueError:
            return None
        if not w & 1:
            return None
        return w >> 29, (w & 0x1FFFFFFF) >> 1

    def field_ref(self, idx):
        off, size = self.sec("fieldRefs")
        if not 0 <= idx < size // 8:
            return None
        tidx, fidx = struct.unpack_from("<ii", self.meta_b, off + 8 * idx)
        t = self.il2cpp_type(tidx)
        if t is None or t[0] not in (0x11, 0x12):
            return None
        tdef = t[1]
        name, ns, _ms, _mc, fstart, fcount = self.md.types[tdef]
        return tdef, fstart + fidx

    def array_elem(self, type_idx):
        t = self.il2cpp_type(type_idx)
        if t is None or t[0] != 0x1D:   # SZARRAY: data -> element Il2CppType
            return None
        code, _ = self.type_at(t[1])
        return ELEM.get(code)

    def rva_data(self, field):
        di = self.defaults.get(field)
        if di is None:
            return None
        return self.sec("fieldAndParameterDefaultValueData")[0] + di

    def literal(self, idx):
        lo, _ = self.sec("stringLiteral")
        n, d = struct.unpack_from("<Ii", self.meta_b, lo + 8 * idx)
        do, _ = self.sec("stringLiteralData")
        return self.meta_b[do + d:do + d + n].decode("utf-8")

    def strings(self, addr, limit=4000):
        """The string literals a method loads, in order, and the string[]
        arrays it creates and fills with literals ({index: text} each)."""
        lits, sarrays = [], []
        _run(self, addr, limit, lits, sarrays)
        return [self.literal(i) for i in lits], [{k: self.literal(i) for k, i in a.items()} for _, a in sarrays]

    def describe(self, addr, limit=400):
        out, arrays = _run(self, addr, limit)
        res = []
        for arr, fref in arrays:
            fr = self.field_ref(fref)
            elem = None
            n = None
            if arr is not None:
                tidx, n = arr.val
                elem = self.array_elem(tidx)
            if fr is None or elem is None or n is None:
                res.append(("array?", fref))
                continue
            at = self.rva_data(fr[1])
            if at is None:
                res.append(("array?", fref))
                continue
            name, fmt, sz = elem
            vals = [struct.unpack_from(fmt, self.meta_b, at + sz * i)[0] for i in range(n)]
            res.append(("array", name, vals))
        for kind, x0, s0 in out:
            q = "" if kind == "ret" else "?"   # "?": after a conditional branch, one path only
            if isinstance(x0, int):
                res.append(("const" + q, _sx(x0 & 0xFFFFFFFF, 32)))
            elif isinstance(s0, float):
                res.append(("const" + q, s0))
            elif isinstance(x0, Sym) and x0.kind == "choice":
                res.append(("choice" + q,) + tuple(_sx(v & 0xFFFFFFFF, 32) if isinstance(v, int) else v
                                                    for v in x0.val))
        return res


def _run(img, addr, limit, lits=None, sarrays=None):
    """Follow a method's straight-line code.  With `lits` / `sarrays` lists it
    also collects the string literals loaded (usage 5 indexes) and, per new
    array, the literals stored into its elements (STR x, [arr, #0x20 + 8 i])."""
    b, e = img.lib, img.elf
    reg = {}
    out, arrays = [], []
    pc = addr
    cond = False   # a conditional branch was passed: the straight-line result may not be the only one
    for _ in range(limit):
        try:
            ins = struct.unpack_from("<I", b, e.off(pc))[0]
        except ValueError:
            break
        rdn, rn = ins & 31, (ins >> 5) & 31
        if ins & 0xFF000010 == 0x54000000 or ins & 0x7E000000 in (0x34000000, 0x36000000):
            cond = True   # B.cond / CBZ / CBNZ / TBZ / TBNZ (not followed)
        if ins & 0xFFC00000 == 0xF9400000:   # LDR x, [xn, #imm]
            v = reg.get(rn)
            imm = ((ins >> 10) & 0xFFF) * 8
            if isinstance(v, Sym) and v.kind == "usage" and imm == 0:
                reg[rdn] = Sym("class", v.val)
                if lits is not None and v.val[0] == 5:
                    lits.append(v.val[1])
                pc += 4
                continue
            if isinstance(v, int):
                u = img.usage(v + imm)
                reg[rdn] = Sym("usage", u) if u else None
            else:
                reg[rdn] = None
            pc += 4
            continue
        if ins & 0xFC000000 == 0x94000000:   # BL
            tgt = pc + (_sx(ins & 0x3FFFFFF, 26) << 2)
            x0, x1 = reg.get(0), reg.get(1)
            if tgt in img.init_array and isinstance(x1, Sym) and x1.kind in ("usage", "class") and x1.val[0] == 4:
                arr = x0 if isinstance(x0, Sym) and x0.kind == "array" else None
                arrays.append((arr, x1.val[1]))
                reg[0] = arr
            elif isinstance(x0, Sym) and x0.kind == "class" and x0.val[0] == 1 and isinstance(x1, int) \
                    and 0 <= x1 < 1 << 20:
                reg[0] = Sym("array", (x0.val[1], x1))
            else:
                reg[0] = Sym("call", tgt)
            for r in range(1, 18):
                reg.pop(r, None)
                reg.pop(("s", r), None)
            reg.pop(("s", 0), None)
            pc += 4
            continue
        if sarrays is not None and ins & 0xFFC00000 == 0xF9000000:   # STR x, [xn, #imm]
            arr, val = reg.get(rn), reg.get(rdn)
            imm = ((ins >> 10) & 0xFFF) * 8
            if isinstance(arr, Sym) and arr.kind == "array" and isinstance(val, Sym) \
                    and val.kind == "class" and val.val[0] == 5 and imm >= 0x20:
                for a, d in sarrays:
                    if a is arr:
                        break
                else:
                    d = {}
                    sarrays.append((arr, d))
                d[(imm - 0x20) // 8] = val.val[1]
        # everything else: one step of the generic evaluator on our register file
        step = _step(img, ins, pc, reg)
        if step == "ret":
            out.append(("ret" if not cond else "ret?", reg.get(0), reg.get(("s", 0))))
            break
        if step == "stop":
            break
        pc += 4
    return out, arrays


def _step(img, ins, pc, reg):
    b, e = img.lib, img.elf
    rdn, rn = ins & 31, (ins >> 5) & 31

    def rd(r):
        return 0 if r == 31 else reg.get(r)

    if ins & 0x9F000000 == 0x90000000:            # ADRP
        imm = ((ins >> 29) & 3) | (((ins >> 5) & 0x7FFFF) << 2)
        reg[rdn] = (pc & ~0xFFF) + (_sx(imm, 21) << 12)
    elif ins & 0x7F800000 == 0x11000000:          # ADD imm
        if rn == 31 or rdn == 31:
            return None   # stack pointer arithmetic
        v = rd(rn)
        reg[rdn] = v + (((ins >> 10) & 0xFFF) << (12 * ((ins >> 22) & 1))) if isinstance(v, int) else None
    elif ins & 0xFFC00000 == 0xBD400000:          # LDR s, [xn, #imm*4]
        v = rd(rn)
        if isinstance(v, int):
            try:
                reg[("s", rdn)] = struct.unpack_from("<f", b, e.off(v + ((ins >> 10) & 0xFFF) * 4))[0]
            except ValueError:
                reg[("s", rdn)] = None
        else:
            reg[("s", rdn)] = None
    elif ins & 0xFFC00000 == 0xB9400000:          # LDR w, [xn, #imm*4]
        reg[rdn] = None
    elif ins & 0x7F800000 == 0x52800000:          # MOVZ
        reg[rdn] = ((ins >> 5) & 0xFFFF) << (16 * ((ins >> 21) & 3))
    elif ins & 0x7F800000 == 0x12800000:          # MOVN
        v = ~(((ins >> 5) & 0xFFFF) << (16 * ((ins >> 21) & 3)))
        reg[rdn] = v & (0xFFFFFFFFFFFFFFFF if ins >> 31 else 0xFFFFFFFF)
    elif ins & 0x7F800000 == 0x72800000:          # MOVK
        sh = 16 * ((ins >> 21) & 3)
        v = reg.get(rdn)
        reg[rdn] = (v & ~(0xFFFF << sh)) | (((ins >> 5) & 0xFFFF) << sh) if isinstance(v, int) else None
    elif ins & 0x7F800000 == 0x32000000:          # ORR imm
        w = 64 if ins >> 31 else 32
        m = _bitmask((ins >> 22) & 1, (ins >> 16) & 63, (ins >> 10) & 63, w)
        v = rd(rn)
        reg[rdn] = (v | m) if isinstance(v, int) and m is not None else None
    elif ins & 0x7F2003E0 == 0x2A0003E0:          # MOV reg
        reg[rdn] = rd((ins >> 16) & 31)
    elif ins & 0xFF201FE0 == 0x1E201000:          # FMOV s, #imm8
        reg[("s", rdn)] = _fimm8((ins >> 13) & 0xFF)
    elif ins & 0xFFFFFC00 == 0x1E270000:          # FMOV s, w
        v = rd(rn)
        reg[("s", rdn)] = struct.unpack("<f", struct.pack("<I", v & 0xFFFFFFFF))[0] if isinstance(v, int) else None
    elif ins & 0x7FE00C00 == 0x1A800000:          # CSEL
        a, b2, eq = rd(rn), rd((ins >> 16) & 31), reg.get("eq")
        c = (ins >> 12) & 15
        if eq is not None and c in (0, 1):   # EQ / NE after a resolved FCMP
            reg[rdn] = a if eq == (c == 0) else b2
        else:
            reg[rdn] = Sym("choice", (a, b2))
    elif ins & 0xFFE0FC00 == 0x1E200800:          # FMUL s
        a, b2 = reg.get(("s", rn)), reg.get(("s", (ins >> 16) & 31))
        reg[("s", rdn)] = struct.unpack("<f", struct.pack("<f", a * b2))[0] \
            if isinstance(a, float) and isinstance(b2, float) else None
    elif ins & 0xFFFFFC00 == 0x1E380000:          # FCVTZS w, s
        a = reg.get(("s", rn))
        if isinstance(a, float) and a == a:
            reg[rdn] = max(-1 << 31, min((1 << 31) - 1, int(a) if abs(a) != float("inf")
                                         else (1 << 31) * (1 if a > 0 else -1))) & 0xFFFFFFFF
        else:
            reg[rdn] = None
    elif ins & 0xFFE0FC1F == 0x1E202000:          # FCMP s, s
        a, b2 = reg.get(("s", rn)), reg.get(("s", (ins >> 16) & 31))
        reg["eq"] = a == b2 if isinstance(a, float) and isinstance(b2, float) else None
    elif ins == 0xD65F03C0:                       # RET
        return "ret"
    elif ins & 0xFC000000 == 0x14000000:          # B
        return "stop"
    elif ins & 0xFFFFFC1F == 0xD63F0000:          # BLR
        for r in range(0, 18):
            reg.pop(r, None)
    elif ins & 0x1F000000 == 0x10000000 or ins & 0x3B000000 == 0x39000000 or ins & 0x3A000000 == 0x28000000:
        # ADR / loads+stores of other sizes / pair ops: a load clobbers its target
        if ins & 0x3B400000 == 0x39400000:
            reg[rdn] = None
        if ins & 0x3A400000 == 0x28400000:   # LDP
            reg[rdn] = None
            reg[(ins >> 10) & 31] = None
    else:
        # unknown data-processing instruction: its destination becomes unknown
        if ins & 0x0E000000 in (0x0A000000, 0x02000000, 0x12000000, 0x10000000):
            reg[rdn] = None
    return None


def main(argv):
    if len(argv) < 3:
        print(__doc__)
        return 2
    meta, lib = im.load_pair(argv[1])
    img = Image(meta, lib)
    for k in sorted(img.tab):
        if not any(k == w or k.startswith(w + ".") for w in argv[2:]):
            continue
        for addr, pc in img.tab[k]:
            if not addr:
                continue
            res = img.describe(addr)
            txt = "; ".join(" ".join(str(x) for x in r) for r in res) or "?"
            print(f"{addr:#x} {k}({pc}): {txt}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
