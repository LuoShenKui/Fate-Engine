import hashlib,json,pathlib,subprocess,sys
build=pathlib.Path('/tmp/fate-restart-runtime-authoring-graph')
base=pathlib.Path('/workspace/scratch/3ab0858d5905/fate-build-agent')
other=base/'build'; src=pathlib.Path('/tmp/fate-restart-runtime/native')
dst=pathlib.Path('/tmp/fate-runtime-authoring-link')
p=build/'.cmake/api/v1/reply'
model=json.loads(next(p.glob('codemodel-v2-*.json')).read_text())['configurations'][0]
byname={t['name']:json.loads((p/t['jsonFile']).read_text()) for t in model['targets']}
rev=subprocess.check_output(['git','-C',str(base/'repo'),'rev-parse','HEAD'],text=True).strip()
assert rev=='58f8f8732540f35c676134371349a49ba7753aea',rev
for t in ['fate_native_authoring','fate_native_project','fate_native_character_motion','fate_native_navigation','fate_native_garment_contacts']:
    for s in byname[t]['sources']:
        path=pathlib.Path(s['path'])
        if path.suffix=='.cpp':
            assert (src/path).read_bytes()==(base/'repo/native'/path).read_bytes(),path
assert (build/'generated/native_builtin_fidelity.h').read_bytes()==(other/'generated/native_builtin_fidelity.h').read_bytes()
obj_dir=other/'CMakeFiles/fate_native_project.dir'
archive=other/'libfate_native_project.a'
original=set(subprocess.check_output(['ar','t',str(archive)],text=True).splitlines())
new_members=set()
for name in ['fate_native_project','fate_native_authoring']:
    members=[obj_dir/(s['path']+'.o') for s in byname[name]['sources'] if pathlib.Path(s['path']).suffix=='.cpp']
    assert all(m.is_file() for m in members),members
    assert not new_members.intersection(m.name for m in members)
    new_members.update(m.name for m in members)
    dest=dst/('lib'+name+'.a')
    assert not dest.exists(),dest
    subprocess.run(['ar','rcs',str(dest),*(str(m) for m in members)],check=True)
    stored=subprocess.check_output(['ar','t',str(dest)],text=True).splitlines()
    assert stored==[m.name for m in members],stored
    print(name,':',len(stored),'members',stored,flush=True)
assert new_members==original,(new_members,original)
print('Original compiler objects reallocated exactly once; production .cpp and generated header exact to graph source baseline.',flush=True)
for target,obj,fixture in [('fate_native_project_readonly_test','native_project_readonly_test.o','navigation.project.json'),('fate_native_editor_test','edit_session_test.o','navigation.project.json'),('fate_native_empty_project_test','empty_project_test.o','.')]:
    libs=[x['fragment'] for x in byname[target]['link']['commandFragments'] if x['role']=='libraries']
    libs=[dst/x if x in ['libfate_native_project.a','libfate_native_authoring.a'] else other/x for x in libs]
    assert all(x.is_file() for x in libs)
    binary=dst/target
    cmd=['c++','-o',str(binary),str(dst/obj),*(str(x) for x in libs)]
    print('link:',target,[x.name for x in libs],flush=True);subprocess.run(cmd,check=True)
    print('run:',target,fixture,flush=True);subprocess.run([str(binary),str(src/'fixtures'/fixture)],check=True)
    if target.endswith('readonly_test'):
        symbols=subprocess.check_output(['nm','-C',str(binary)],text=True)
        assert 'NativeEditSession::' not in symbols,'runtime-only executable includes authoring symbols'
    else:
        symbols=subprocess.check_output(['nm','-C',str(binary)],text=True)
        assert 'NativeEditSession::' in symbols,'authoring consumer did not link authoring symbols'
    print(target,'PASS',flush=True)
