#!/usr/bin/env python3
"""Dump the UI canvases of the user's Color package as an indented tree.

    .venv/bin/python -I tools/color_ui_dump.py <Color XAPK> [Canvas ...] > tree.txt

Per GameObject: its RectTransform (anchors, position, size, pivot, scale) and
every MonoBehaviour, with its serialized fields read through the IL2CPP
metadata (builder/totm_builder/il2cpp_serial.py). PPtrs to sprites, fonts and
audio clips are shown by name. Without Canvas names, every root that has a
Canvas is dumped. Developer tool for docs/research/color-ui.md; it prints
layout numbers and label strings to the terminal and writes nothing.
"""
import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'builder'))
from totm_builder import il2cpp_consts as ic   # noqa: E402
from totm_builder import il2cpp_methods as im  # noqa: E402
from totm_builder import il2cpp_serial as ser  # noqa: E402
from totm_builder import totm_extract          # noqa: E402


def _component(c):
    return (c.component if hasattr(c, 'component') else c[1]).deref()


def _zdeg(q):
    """a quaternion's turn about z in degrees (UI elements only turn in-plane)"""
    import math
    return round(math.degrees(2 * math.atan2(q.z, q.w)), 2)


class Dumper:
    def __init__(self, apk):
        import UnityPy
        self.env = UnityPy.load(totm_extract.extract_unity(apk))
        meta, lib = im.load_pair(apk)
        self.schema = ser.Schema(ic.Image(meta, lib))
        self.tdefs = {}

    def tdef(self, script):
        key = (script.m_Namespace, script.m_ClassName)
        if key not in self.tdefs:
            full = '.'.join(k for k in key if k)
            c = [t for t in self.schema.by_name.get(script.m_ClassName, [])
                 if self.schema.full_name(t) == full]
            self.tdefs[key] = c[0] if len(c) == 1 else None
        return self.tdefs[key]

    def fields(self, o, script):
        """the MonoBehaviour's serialized fields, PPtrs replaced by names"""
        t = self.tdef(script)
        if t is None:
            return None
        r = ser.Reader(self.schema, o.get_raw_data())
        r.pptr(); r.take('<B'); r.align(); r.pptr(); r.string()
        data = r.obj(t)
        return self.names(o, data) if r.p == len(r.b) else None

    def builtin(self, o, cls):
        """UnityEngine.UI Image / Text / layout groups (not in Assembly-CSharp):
        the fields the port needs, read raw (Unity 2019.4+ layout)"""
        r = ser.Reader(self.schema, o.get_raw_data())
        r.pptr(); r.take('<B'); r.align(); r.pptr(); r.string()   # GameObject, m_Enabled, m_Script, m_Name
        if cls in ('HorizontalLayoutGroup', 'VerticalLayoutGroup'):
            pad = r.take('<4i'); align = r.take('<i'); spacing = r.take('<f')
            return {'pad': list(pad), 'align': align, 'spacing': round(spacing, 3),
                    'expand/control/scale': list(r.take('<6B'))}
        r.pptr(); col = r.take('<4f'); r.take('<B'); r.align(); r.take('<4f'); r.take('<B'); r.align()
        for _ in range(r.take('<i')):                               # m_OnCullStateChanged calls
            r.pptr(); r.string(); r.string(); r.take('<i'); r.pptr(); r.string(); r.take('<i'); r.take('<f'); r.string()
            r.take('<B'); r.align(); r.take('<i')
        c = '#%02x%02x%02x/%.2f' % (*(int(round(x * 255)) for x in col[:3]), col[3])
        if cls == 'Image':
            sprite = self.names(o, r.pptr())
            out = {'sprite': sprite and sprite.split(':')[-1], 'col': c, 'type': r.take('<i')}
            if out['type'] == 3:   # Filled: m_PreserveAspect, m_FillCenter, then the fill fields
                r.take('<B'); r.align(); r.take('<B'); r.align()
                out['fill'] = {'method': r.take('<i'), 'amount': round(r.take('<f'), 3)}
                out['fill']['clockwise'] = r.take('<B'); r.align()
                out['fill']['origin'] = r.take('<i')
            return out
        font = self.names(o, r.pptr()); size = r.take('<i'); r.take('<i'); r.take('<B'); r.align()
        r.take('<ii'); align = r.take('<i')
        r.take('<B'); r.align(); r.take('<B'); r.align(); r.take('<ii'); r.take('<f')
        return {'text': r.string(), 'size': size, 'align': align, 'col': c, 'font': font and font.split(':')[-1]}

    def names(self, owner, v):
        if isinstance(v, dict) and set(v) == {'file', 'path_id'}:
            if not v['path_id']:
                return None
            target = ser.pptr_target(owner, v)
            if target is None:
                return '<ext>'
            try:
                obj = target.read(check_read=False)
                name = getattr(obj, 'm_Name', '') or ''
                if not name and hasattr(obj, 'm_GameObject'):
                    name = obj.m_GameObject.deref().read().m_Name
                return f'{target.type.name}:{name}'
            except Exception:
                return f'{target.type.name}:?'
        if isinstance(v, dict):
            return {k: self.names(owner, x) for k, x in v.items()}
        if isinstance(v, list):
            return [self.names(owner, x) for x in v]
        if isinstance(v, float):
            return round(v, 3)
        return v

    def walk(self, go, depth, out):
        pad = '  ' * depth
        out.append(f'{pad}{go.m_Name}{"" if go.m_IsActive else " [off]"}')
        children = []
        for c in go.m_Component:
            ptr = _component(c)
            kind = ptr.type.name
            if kind in ('Transform', 'RectTransform'):
                tr = ptr.read()
                children = tr.m_Children
                if kind == 'RectTransform':
                    f = lambda v: f'({v.x:g},{v.y:g})'   # noqa: E731
                    out.append(f'{pad}  . RT a={f(tr.m_AnchorMin)}-{f(tr.m_AnchorMax)} pos={f(tr.m_AnchoredPosition)}'
                               f' size={f(tr.m_SizeDelta)} piv={f(tr.m_Pivot)} sc={tr.m_LocalScale.x:g},{tr.m_LocalScale.y:g}'
                               f' rot={_zdeg(tr.m_LocalRotation):g}')
            elif kind == 'MonoBehaviour':
                try:
                    mb = ptr.read(check_read=False)
                    script = mb.m_Script.deref().read()
                    data = self.fields(ptr, script)
                    if data is None and script.m_ClassName in ('Image', 'Text', 'HorizontalLayoutGroup',
                                                               'VerticalLayoutGroup'):
                        data = self.builtin(ptr, script.m_ClassName)
                except Exception as e:
                    out.append(f'{pad}  . MonoBehaviour <{e}>')
                    continue
                on = '' if mb.m_Enabled else ' [off]'
                body = '' if data is None else ' ' + json.dumps(data, ensure_ascii=False)
                out.append(f'{pad}  . {script.m_ClassName}{on}{body}')
            elif kind not in ('CanvasRenderer',):
                out.append(f'{pad}  . {kind}')
        for ch in children:
            self.walk(ch.deref().read().m_GameObject.deref().read(), depth + 1, out)

    def roots(self, wanted):
        for o in self.env.objects:
            if o.type.name != 'GameObject':
                continue
            go = o.read()
            if wanted and go.m_Name not in wanted:
                continue
            kinds = {_component(c).type.name: _component(c) for c in go.m_Component}
            tr = kinds.get('RectTransform') or kinds.get('Transform')
            if tr is None or tr.read().m_Father.m_PathID:
                continue
            if 'Canvas' in kinds or (wanted and go.m_Name in wanted):   # a named root: prefabs too
                yield go


def main(argv):
    if len(argv) < 2:
        print(__doc__)
        return 2
    d = Dumper(argv[1])
    out = []
    for go in d.roots(set(argv[2:])):
        d.walk(go, 0, out)
    print('\n'.join(out))
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv))
