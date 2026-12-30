import json,pathlib,re,sys
build=pathlib.Path(sys.argv[1]).resolve()
root=pathlib.Path(sys.argv[2]).resolve()
p=build/'.cmake/api/v1/reply'
m=json.loads(next(p.glob('codemodel-v2-*.json')).read_text()); c=m['configurations'][0]
byid={t['id']:json.loads((p/t['jsonFile']).read_text()) for t in c['targets']}; byname={t['name']:t for t in byid.values()}
def closure(t):
    seen=set(); stack=[t]
    while stack:
        item=stack.pop()
        if item['id'] not in seen:
            seen.add(item['id']);stack.extend(byid[d['id']] for d in item.get('dependencies',[]))
    return sorted(byid[id]['name'] for id in seen)
a=byname['fate_native_authoring']; b=byname['fate_native_project']
assert {pathlib.Path(s['path']).name for s in a['sources']}=={'native_edit_session.cpp','native_recipe_save.cpp'}
assert not {s['path'] for s in a['sources']}&{s['path'] for s in b['sources']}
assert 'fate_native_project' in closure(a)
for name in ('fate_native_project','fate_native_project_readonly_test','fate_native_scene_renderer','fate_native_jolt_garment'):
    t=byname[name]; deps=closure(t); assert 'fate_native_authoring' not in deps,(name,deps); print(name,'Fate closure:',[x for x in deps if x.startswith('fate_native_')])
seen=[]
for name,t in byname.items():
    if not name.startswith('fate_native_'):continue
    for e in t.get('sources',[]):
        path=root/e['path']
        if path.is_file() and path.suffix=='.cpp' and re.search(r'NativeEditSession|native_edit_session\.h|editor_workspace\.h|editor_export\.h',path.read_text(errors='replace')):
            assert 'fate_native_authoring' in closure(t),(name,path);seen.append(name);break
print('CMake generated targets with explicit/transitive authoring edge:',len(seen));print('\n'.join(seen))
for name in ('fate_native_project_readonly_test','fate_native_editor_test','fate_native_original_creator_base_test','fate_native_original_creator_motion_reject_test'):
    t=byname[name]; libs=[x['fragment'] for x in t.get('link',{}).get('commandFragments',[]) if x['role']=='libraries'];print(name,'link libraries',libs)
    assert ('libfate_native_authoring.a' in libs)==(name!='fate_native_project_readonly_test')
print('generated dependency/link proof PASS')
