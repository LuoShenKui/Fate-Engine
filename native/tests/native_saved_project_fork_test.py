"""Real repo-owned scene/skin/Fidelity/Brick closure; no native display."""
import hashlib,json,shutil,subprocess,sys,tempfile
from pathlib import Path

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def dump(p,j):p.write_text(json.dumps(j,indent=2)+'\n')
def inventory(root):
    return {p.relative_to(root).as_posix():('link',str(p.readlink()))if p.is_symlink()else ('file',sha(p),p.stat().st_size)if p.is_file()else ('dir',)for p in root.rglob('*')}
def stage(root,source):
    fixtures=source/'native/fixtures';root.mkdir()
    for n in ('navigation.project.json','navigation.recipe.json','navigation.brick.lock.json','navigation.asset.json','navigation_ring.glb'):
        shutil.copyfile(fixtures/n,root/n)
    project=root/'navigation.project.json';doc=json.loads(project.read_text())
    lock=root/'navigation.brick.lock.json';j=json.loads(lock.read_text())
    package=root/'door';package.mkdir();shutil.copyfile(source/'systems/brick/packages/door/manifest.json',package/'manifest.json')
    assert j['packages'][0]['checksum']=='sha256:'+sha(package/'manifest.json')
    j['packages'][0]['source']['uri']='file://door';dump(lock,j)
    style=root/'fidelity';style.mkdir();presets=[]
    for name in ('classic-cel','bishoujo','volumetric-anime'):
        for ext in ('.json','.ramp.json'):
            shutil.copyfile(source/'style/profiles/anime/native-fidelity'/(name+ext),style/(name+ext))
        p=style/(name+'.json');presets.append({'path':'fidelity/'+p.name,'sha256':sha(p)})
    doc.pop('anime_ramp_profile');doc['fidelity']={'default':'classic-cel','presets':presets}
    actor=root/'actor';actor.mkdir();shutil.copyfile(fixtures/'skinned_triangle.glb',actor/'actor.glb')
    m=json.loads((root/'navigation.asset.json').read_text());m['asset'].update(id='fate.character.synthetic.fork-fixture',name='Synthetic skinned fork fixture',type='CharacterAsset')
    m['runtime'].update(entry='actor.glb',sha256=sha(actor/'actor.glb'));dump(actor/'actor.asset.json',m)
    doc['character']={'asset_manifest':'actor/actor.asset.json','binding':'scene','position_meters':[2,0,0]};dump(project,doc)
    props=root/'props';props.mkdir()
    for n in ('navigation.asset.json','navigation_ring.glb'):shutil.copyfile(root/n,props/n)
    recipe=root/'navigation.recipe.json';x=json.loads(recipe.read_text())
    x['static_instances']=[{'id':'prop','asset_manifest':'props/navigation.asset.json','runtime_sha256':sha(props/'navigation_ring.glb'),
                            'position_meters':[20,0,0],'collision_mode':'visual_only'}];dump(recipe,x)
    (root/'unbound-not-a-backup.txt').write_text('Explicitly not in loader closure.')
    return project

def invoke(exe,*args):
    run=subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=120)
    print(run.stdout+run.stderr,end='')
    assert run.returncode==0,(args,run.returncode)
def main(exe,source):
    exe,source=Path(exe).resolve(),Path(source).resolve()
    with tempfile.TemporaryDirectory(prefix='fate-saved-project-fork-')as td:
        root=Path(td);old=root/'original';p=stage(old,source);before=inventory(old)
        fork=root/'editable-fork';invoke(exe,p,fork,'fork')
        assert inventory(old)==before,'Original inventory changed'
        copied=inventory(fork)
        expected={k:v for k,v in before.items()if k!='unbound-not-a-backup.txt'}
        assert set(copied)==set(expected),'Fork did not contain exactly the bound closure'
        assert {k for k in expected if copied[k]!=expected[k]}=={'navigation.recipe.json'}
        assert not (fork/'unbound-not-a-backup.txt').exists()
        assert not (root/'editable-fork.fate-fork-pending').exists()
        # All refusal fixture inputs are valid under the ordinary native loader.
        cat=root/'catalogued';shutil.copytree(old,cat)
        cp=cat/p.name;j=json.loads(cp.read_text());j['editor_character_cook_template']='unconsumed.json';dump(cp,j)
        cat_before=inventory(cat);invoke(exe,cp,root/'catalog-fork','refuse','editor-only asset catalog')
        assert inventory(cat)==cat_before
        outside=root/'outside';outside.mkdir();shutil.copyfile(old/'actor/actor.glb',outside/'actor.glb')
        foreign=root/'nonlocal';shutil.copytree(old,foreign)
        m=foreign/'actor/actor.asset.json';j=json.loads(m.read_text());j['runtime']['entry']='../../outside/actor.glb';dump(m,j)
        foreign_before=inventory(foreign);invoke(exe,foreign/p.name,root/'nonlocal-fork','refuse','Reopen a saved local Project')
        assert inventory(foreign)==foreign_before
        # Windows symlink creation can be unavailable without developer mode.
        symlink=root/'symlink';shutil.copytree(old,symlink);link=symlink/'actor/actor.glb';link.unlink()
        try:link.symlink_to(outside/'actor.glb')
        except OSError:
            if sys.platform!='win32':raise
            print('Host cannot make symlinks; symlink-specific case skipped.')
        else:
            link_before=inventory(symlink);invoke(exe,symlink/p.name,root/'symlink-fork','refuse','Reopen a saved local Project')
            assert inventory(symlink)==link_before
        assert sha(outside/'actor.glb')==sha(old/'actor/actor.glb')
        print('Original exact inventory, bound-only fork, three independent Recipe edits and refusal fixtures verified.')
if __name__=='__main__':main(*sys.argv[1:])
