"""Exact owner-private historical three-hair direct catalog, no artificial art."""
import hashlib,json,shutil,subprocess,sys,tempfile
from pathlib import Path,PurePosixPath
AUTH=Path(__file__).resolve().parents[1]/'authoring/character'
sys.path.insert(0,str(AUTH))
from recover_original_physical_template import Archive,B25_SHA,recover,relative,hash_bytes

PREFIX='full-original-catalog/'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def dump(p,j):p.write_text(json.dumps(j,indent=2)+'\n')
def tree(root):
    return {p.relative_to(root).as_posix():('link',str(p.readlink()))if p.is_symlink()else ('file',sha(p),p.stat().st_size)if p.is_file()else ('dir',)for p in root.rglob('*')}
def stage(root,b25,n130,physical):
    recover(b25,n130,physical)
    root.mkdir()
    receipt=json.loads((physical/'recovery-receipt.json').read_text())
    for name,record in receipt['files'].items():
        if record['origin']!='N130':continue
        src=physical/relative(name);assert sha(src)==record['sha256'];out=root/relative(name)
        out.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(src,out)
    a=Archive(b25,B25_SHA)
    try:
        def copy(name,expected=None):
            name=relative(name);data=a.read(PREFIX+name)
            if expected is not None:assert hash_bytes(data)==expected
            out=root/name;out.parent.mkdir(parents=True,exist_ok=True)
            if out.exists():assert out.read_bytes()==data
            else:out.write_bytes(data)
            return data
        original=a.read(PREFIX+'body-regression.project.json');doc=json.loads(original)
        # Diagnostic only: explicitly isolate the direct hair category.
        assert set(k for k in doc if k.startswith('editor_'))=={'editor_original_base_families','editor_character_cook_template','editor_hair_modules'}
        doc.pop('editor_original_base_families');doc.pop('editor_character_cook_template')
        original_physical=json.loads((physical/'physical-template.project.json').read_text())
        assert all(doc[k]==original_physical[k]for k in ('recipe','brick_lockfile','fidelity','asset_manifest'))
        catalog=doc['editor_hair_modules'];entries=json.loads(copy(catalog['path'],catalog['sha256']))['variants']
        assert catalog['sha256']=='b936a49abdfdb7e882c93e386ebd35eae307997d231732a8af21602118b169cf'
        assert [v['id']for v in entries]==['bob','pixie','ponytail']
        for v in entries:
            manifest=json.loads(copy(v['asset_manifest']));runtime=manifest['runtime']
            assert runtime['sha256']==v['asset_sha256']
            copy((PurePosixPath(v['asset_manifest']).parent/relative(runtime['entry'])).as_posix(),runtime['sha256'])
            m=v['material_profile'];profile=json.loads(copy(m['path'],m['sha256']))
            for slot in profile['materials'].values():
                for k in ('face_field','internal_ink_distance'):
                    if k in slot:
                        field=slot[k];copy((PurePosixPath(m['path']).parent/relative(field['png'])).as_posix(),field['sha256'])
        identity=doc['character']['identity_profile'];copy(identity['path'],identity['sha256'])
        dest=root/'direct-hair-diagnostic.project.json';dump(dest,doc)
        return dest
    finally:a.close()
def run(exe,*args):
    p=subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=300)
    print(p.stdout+p.stderr,end='');assert p.returncode==0,(args,p.returncode)
    return p.stdout
def parsed(log):
    token=[line.split(',')[1]for line in log.splitlines()if line.startswith('HairReviewToken,')]
    deps={}
    for line in log.splitlines():
        if not line.startswith('HairReviewDependency,'):continue
        _,p,h,n=line.split(',');assert p not in deps;deps[p]=('file',h,int(n))
    assert len(token)==1 and len(token[0])==64
    return token[0],deps
def main(exe,b25,n130):
    exe,b25,n130=(Path(x).resolve(strict=True)for x in (exe,b25,n130))
    with tempfile.TemporaryDirectory(prefix='fate-hair-review-')as folder:
        root=Path(folder);source=root/'source';p=stage(source,b25,n130,root/'physical')
        marker=source/'unconsumed-not-a-catalog.txt';marker.write_text('unrelated')
        baseline=tree(source)
        prior,deps=parsed(run(exe,p,'review'))
        expected={k:v for k,v in baseline.items()if v[0]=='file'and k!=marker.name}
        assert deps==expected and tree(source)==baseline,'Incomplete/unconsumed actual closure or mutation'
        # Changing unrelated bytes does not affect explicitly reviewed closure.
        marker.write_text('different unrelated bytes')
        unrelated,actual=parsed(run(exe,p,'review'));assert unrelated==prior and actual==deps
        marker.write_text('unrelated')
        def mutate(path,bytes_,reason,token=None):
            old=path.read_bytes()
            try:
                path.write_bytes(bytes_)
                args=[p,'refuse',reason]+([token]if token else [])
                run(exe,*args)
            finally:path.write_bytes(old)
            assert tree(source)==baseline
        pixie=source/'families/standard/classic/pixie'
        glb=pixie/'character.glb';raw=glb.read_bytes()
        mutate(glb,raw[:-1]+bytes([raw[-1]^1]),'Character GLB checksum mismatch')
        # A sparse oversized actual inactive payload is refused by the
        # observer before the native loader can read/allocate it. Never hash
        # or read the oversized fixture; restore its exact original bytes.
        try:
            with glb.open('r+b') as f:f.truncate(128*1024*1024+1)
            run(exe,p,'refuse','bounded pre-read file size')
        finally:glb.write_bytes(raw)
        assert tree(source)==baseline
        profile=pixie/'material.json';mutate(profile,profile.read_bytes()+b'\n','Identity profile changed on disk')
        face=next(pixie.glob('face-*.png'));raw=face.read_bytes()
        mutate(face,raw[:-1]+bytes([raw[-1]^1]),'Face field image checksum mismatch')
        manifest=pixie/'character.asset.json'
        # Actual valid changed manifest requires explicit review token revision.
        mutate(manifest,manifest.read_bytes()+b'\n ','Hair catalog review closure changed',prior)
        doc=json.loads(p.read_text());cat=source/doc['editor_hair_modules']['path'];old_cat=cat.read_bytes();old_p=p.read_bytes()
        try:
            j=json.loads(old_cat);j['variants'][1]['asset_manifest']='../outside/character.asset.json'
            dump(cat,j);doc['editor_hair_modules']['sha256']=sha(cat);dump(p,doc)
            run(exe,p,'refuse','Invalid or duplicate hair module member')
        finally:cat.write_bytes(old_cat);p.write_bytes(old_p)
        assert tree(source)==baseline
        doc=json.loads(old_p);doc['editor_original_base_families']={'path':'unconsumed.json','sha256':'0'*64}
        mutate(p,(json.dumps(doc,indent=2)+'\n').encode(),'Unsupported sibling editor catalog')
        backup=source/'identical-inactive-profile.json';shutil.copyfile(profile,backup)
        profile.unlink()
        try:
            try:profile.symlink_to(backup)
            except OSError:
                if sys.platform!='win32':raise
                print('Host cannot make symlinks; symlink-specific case skipped.')
            else:run(exe,p,'refuse','regular local file without symlinks')
        finally:
            if profile.is_symlink():profile.unlink()
            shutil.copyfile(backup,profile);backup.unlink()
        assert tree(source)==baseline
        final,actual=parsed(run(exe,p,'review'));assert final==prior and actual==deps and tree(source)==baseline
        print('Read-only exact direct catalog closure, inactive payload/material/face/token/path/symlink/sibling negatives, unchanged source.')
        fork=root/'reviewed-hair-fork'
        # A valid ordinary Project carrying another editor-only catalog is
        # still ineligible even for an explicit reviewed hair fork.
        old=p.read_bytes()
        try:
            j=json.loads(old);j['editor_original_motion_catalog']={'path':'unconsumed.json','sha256':'0'*64};dump(p,j)
            run(exe,p,'fork-refuse',fork,'Unsupported sibling editor catalog')
        finally:p.write_bytes(old)
        assert tree(source)==baseline
        run(exe,p,'fork',fork,prior)
        assert tree(source)==baseline and not (root/'reviewed-hair-fork.fate-fork-pending').exists()
        fork_before=tree(fork)
        assert {k:v for k,v in fork_before.items()if v[0]=='file'}==deps
        assert not (fork/marker.name).exists()
        # Independent source-hidden use: move only the disposable fixture,
        # keep the verified catalog fork and use the normal selection API.
        hidden=root/'original-source-hidden';source.rename(hidden)
        assert not source.exists()and tree(hidden)==baseline
        run(exe,fork/p.name,'select',prior)
        assert tree(hidden)==baseline
        after=tree(fork)
        assert set(fork_before)<=set(after)
        changed={k for k in fork_before if after[k]!=fork_before[k]}
        assert changed=={p.name,'n129-selected-upper-front34.recipe.json'},changed
        for name in set(after)-set(fork_before):
            assert after[name][0]=='file'and name.startswith('character-identity-')and name.endswith('.json')
            assert name=='character-identity-'+after[name][1]+'.json'
        print('Reviewed hair catalog fork exact union closure and independent source-hidden pixie/ponytail/bob selection, original identity weights retained, local Recipe Save/Reopen.')

if __name__=='__main__':main(*sys.argv[1:])
