#!/usr/bin/env python3
"""Export Unity UI transform hierarchies for comparing the PSP implementation.

Usage: .venv/bin/python tools/ui_inventory.py data.unity3d output.json
MonoBehaviour fields may require the original Unity type trees; this tool does
not assume that a transform name or layout is sufficient to recover behavior.
"""
import json
import sys
import UnityPy

env = UnityPy.load(sys.argv[1])
names = ('popup', 'canvas', 'shop', 'levelcompleted', 'levelprogress',
         'screenmain', 'screenstory', 'screengame', 'screenpvp')


def vector(v):
    return [round(v.x, 3), round(v.y, 3)]


def node(ptr, depth=0):
    if depth > 30:
        return {'error': 'depth limit'}
    try:
        t = ptr.read()
        go = t.m_GameObject.read()
        return {'name': go.m_Name,
                'position': vector(t.m_AnchoredPosition),
                'size': vector(t.m_SizeDelta),
                'anchor_min': vector(t.m_AnchorMin),
                'anchor_max': vector(t.m_AnchorMax),
                'children': [node(child, depth + 1) for child in t.m_Children]}
    except Exception as exc:
        return {'error': str(exc)}


screens = []
for obj in env.objects:
    if obj.type.name != 'GameObject':
        continue
    go = obj.read()
    if not any(name in go.m_Name.lower() for name in names):
        continue
    for component in go.m_Component:
        try:
            transform = component.component.read()
            if transform.__class__.__name__ == 'RectTransform':
                screens.append(node(component.component))
                break
        except Exception:
            continue

with open(sys.argv[2], 'w', encoding='utf-8') as f:
    json.dump(screens, f, ensure_ascii=False, indent=2)
print(f'{len(screens)} UI hierarchies -> {sys.argv[2]}')
