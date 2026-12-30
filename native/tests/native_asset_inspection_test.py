"""Actual read-only inspector against fresh owner-private cooked assets.
No original payload re-signing or test mutation outside the isolated clone.
"""
import hashlib,json,shutil,subprocess,sys,tempfile
from pathlib import Path,PurePosixPath

def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
def tree(root):
    out={}
    for p in root.rglob('*'):
        if p.is_symlink():raise ValueError('Private fixture contains symlink')
        if p.is_file():out[p.relative_to(root).as_posix()]=sha(p)
        elif p.is_dir():out[p.relative_to(root).as_posix()+'/']='directory'
        else:raise ValueError('Nonregular fixture entry')
    return out

def local(root,rel):
    p=PurePosixPath(rel)
    if p.is_absolute() or not p.parts or '..' in p.parts or '.' in p.parts or '\\' in rel or ':' in rel:raise ValueError('Unsafe signed path')
    candidate=root/Path(*p.parts);q=candidate.resolve(strict=True)
    if not q.is_relative_to(root) or q!=candidate or not q.is_file():raise ValueError('Non-local signed path')
    return q

def copy_asset(project,folder):
    d=json.loads(project.read_bytes());manifest=local(project.parent,d['character']['asset_manifest']);m=json.loads(manifest.read_bytes());runtime=local(manifest.parent,m['runtime']['entry'])
    if sha(runtime)!=m['runtime']['sha256']:raise ValueError('Exact source runtime digest mismatch')
    folder.mkdir();shutil.copyfile(manifest,folder/'character.asset.json');target=folder/Path(*PurePosixPath(m['runtime']['entry']).parts);target.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(runtime,target)

def main(binary,project,candidate):
    binary,project,candidate=(Path(x).resolve(strict=True)for x in (binary,project,candidate));old_before=tree(project.parent);new_before=tree(candidate.parent)
    with tempfile.TemporaryDirectory(prefix='fate-asset-inspection-') as tmp:
        staged=Path(tmp)/'project';shutil.copytree(project.parent,staged);copy_asset(candidate,staged/'unbound-review');copy_asset(project,staged/'unbound-same-content')
        before=tree(staged)
        p=subprocess.run([str(binary),str(staged/project.name),'unbound-review/character.asset.json'],capture_output=True,text=True,timeout=180)
        print(p.stdout+p.stderr,end='');assert p.returncode==0,p.returncode
        assert tree(staged)==before,'Inspection test mutated private clone inventory'
    assert tree(project.parent)==old_before and tree(candidate.parent)==new_before,'Original fixture source mutated'
if __name__=='__main__':main(*sys.argv[1:])
