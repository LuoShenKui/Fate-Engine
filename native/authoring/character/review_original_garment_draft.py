"""Review exact unsigned cage JSON with existing native draft reviewer on isolated clone.
No source edits, no published Project or material revision, no art approval.
The native gate is the existing 168/336 original physical cloth/Ozz test.
"""
import argparse, hashlib, json, os, shutil, subprocess, tempfile
from pathlib import Path

def sha(path):
    with path.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def inventory(root):
    rows={}
    for p in sorted(root.rglob('*')):
        if p.is_symlink():raise ValueError('Private source must contain no symlinks')
        if p.is_file():rows[p.relative_to(root).as_posix()]=sha(p)
        elif p.is_dir():rows[p.relative_to(root).as_posix()+'/']='directory'
        else:raise ValueError('Private source must contain ordinary files/directories only')
    return rows

def digest_tree(rows):return hashlib.sha256(json.dumps(rows,sort_keys=True,separators=(',',':')).encode()).hexdigest()

def review(binary,project,draft,expected,binary_expected,slot,receipt):
    binary,project,draft=(p.resolve(strict=True) for p in (binary,project,draft));root=project.parent
    receipt=receipt.absolute();parent=receipt.parent.resolve(strict=True)
    if receipt.exists() or receipt.is_symlink() or parent.is_relative_to(root):raise ValueError('Choose fresh receipt outside source Project')
    if not(0<draft.stat().st_size<=256*1024) or sha(draft)!=expected:raise ValueError('Exact bounded draft SHA256 mismatch')
    if not binary.is_file() or not os.access(binary,os.X_OK):raise ValueError('Actual native draft reviewer required')
    source=inventory(root);binary_sha=sha(binary)
    if binary_sha!=binary_expected:raise ValueError('Native reviewer hash does not match exact selected build')
    with tempfile.TemporaryDirectory(prefix='.fate-garment-review-',dir=parent) as temp:
        staged=Path(temp)/'project';shutil.copytree(root,staged)
        if inventory(staged)!=source:raise ValueError('Clone does not match original inventory')
        draft_name='reviewed-unsigned-garment-cage.json';staged_draft=staged/draft_name
        with staged_draft.open('xb') as f:f.write(draft.read_bytes())
        if sha(staged_draft)!=expected:raise ValueError('Draft changed during staging')
        before=inventory(staged)
        p=subprocess.run([str(binary),str(staged/project.name),slot,draft_name,expected],capture_output=True,text=True,timeout=240)
        after=inventory(staged)
        if after!=before:raise ValueError('Native dry-run changed clone inventory; never publish this candidate')
        if inventory(root)!=source or sha(draft)!=expected or sha(binary)!=binary_sha:raise ValueError('Original source, draft or reviewer changed')
        success=p.returncode==0 and f'DraftGarmentReview,strict_physical_pass,descriptor_unchanged,publication_refused,sha256={expected}' in p.stdout
        evidence={'schema':1,'kind':'unsigned_original_garment_cage_draft_review','project_sha256':source[project.name], 'original_inventory_sha256':digest_tree(source), 'draft_sha256':expected,'native_reviewer_sha256':binary_sha,'material_slot':slot,'native_returncode':p.returncode,'strict_physical_pass':success,'original_inventory_unchanged':True,'clone_inventory_unchanged':True,'automatic_signing':False,'published':False,'visual_accepted':False,'native_stdout':p.stdout,'native_stderr':p.stderr}
        with receipt.open('x') as f:json.dump(evidence,f,indent=2);f.write('\n')
    return success

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for n in ('binary','project','draft','receipt'):p.add_argument('--'+n,type=Path,required=True)
    p.add_argument('--draft-sha256',required=True);p.add_argument('--binary-sha256',required=True);p.add_argument('--slot',required=True)
    a=p.parse_args()
    try:return 0 if review(a.binary,a.project,a.draft,a.draft_sha256,a.binary_sha256,a.slot,a.receipt) else 1
    except (ValueError,OSError,subprocess.SubprocessError) as e:p.exit(1,f'Draft review refused: {e}\n')
if __name__=='__main__':raise SystemExit(main())
