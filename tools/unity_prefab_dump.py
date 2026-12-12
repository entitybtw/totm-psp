# Dump a Unity GameObject hierarchy and its components: unity_prefab_dump.py <bundle> <path_id>
import sys, UnityPy
env=UnityPy.load(sys.argv[1]); target=int(sys.argv[2])
objs={o.path_id:o for o in env.objects}
def comps(go):
    for c in go.m_Component:
        ptr=c.component if hasattr(c,'component') else c[1]
        try:
            o=ptr.deref()
        except Exception as e:
            print('  ?',e); continue
        t=o.type.name
        try: tt=o.read_typetree()
        except Exception as e: tt={'err':str(e)}
        yield t,tt,o
def walk(go,ind=0):
    print(' '*ind+'GO',go.m_Name, 'active',go.m_IsActive)
    for t,tt,o in comps(go):
        if t=='Transform':
            print(' '*ind+'  Transform pos',tt.get('m_LocalPosition'),'scale',tt.get('m_LocalScale'))
            for ch in tt.get('m_Children',[]):
                tr=objs[ch['m_PathID']].read_typetree()
                walk(objs[tr['m_GameObject']['m_PathID']].read(),ind+4)
        else:
            s={k:v for k,v in tt.items() if k not in ('m_GameObject',)}
            txt=str(s)
            print(' '*ind+'  ',t,txt[:1500])
walk(objs[target].read())
