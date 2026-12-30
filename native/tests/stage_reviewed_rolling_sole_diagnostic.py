"""Stage the exact known Body-v03 old-Move reviewed-sole diagnostic.

Only use the original private Body-v03 signed baseline. No new motion is
authored, admitted or approved; preserve original bytes, clone and introduce
only the reviewed-pivot descriptor and a stale-Move negative. The rigid
landmarks/keys are the existing native_reviewed_support_pivot_test fixture.
"""
import copy
import hashlib
import json
from pathlib import Path
import shutil
import sys

EXPECTED_BODY="dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9"
EXPECTED_OLD_MOVE="82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64"

def sha(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()

def local(root,path):
    q=(root/path).resolve(strict=True)
    if not q.is_relative_to(root) or not q.is_file():raise ValueError("nonlocal signed dependency")
    return q

def inventory(root):
    out={}
    for p in root.rglob('*'):
        if p.is_symlink():raise ValueError("private source symlink")
        if p.is_file():out[str(p.relative_to(root))]=sha(p)
    return out

def main(source,out):
    source=Path(source).resolve(strict=True);out=Path(out).resolve()
    if out.exists() or out.is_relative_to(source.parent):raise ValueError("new isolated diagnostic required")
    before=inventory(source.parent);doc=json.loads(source.read_bytes())
    actor=doc['character'];loc=actor['locomotion'];move=loc['move']
    if move['sha256']!=EXPECTED_OLD_MOVE or sha(local(source.parent,move['path']))!=EXPECTED_OLD_MOVE or actor['presentation_pose_hz']!=12:
        raise ValueError("exact known old Move/fixed12 required")
    manifest=local(source.parent,actor['asset_manifest']);runtime=json.loads(manifest.read_bytes())['runtime']
    body=sha(local(manifest.parent,runtime['entry']))
    if body!=runtime['sha256'] or body!=EXPECTED_BODY:raise ValueError("exact known Body-v03 runtime required")
    shutil.copytree(source.parent,out)
    positive=copy.deepcopy(doc)
    for side,name in enumerate(('left','right')):
        chain=positive['character']['locomotion']['walk_support'][name]
        sign=1 if side else -1
        chain.pop('contact_offset_m')
        chain['phase']=[.5,.9,.015] if side else [0,.4,.015]
        chain['contact_pivot']={
            'version':1,'coordinate_space':'ankle_rest_local_m','sole_material':'Fate_BaseBody_Neutral','move_sha256':EXPECTED_OLD_MOVE,
            'heel_flat_toe_local_m':{'heel':[sign*.0021942561,-.0019689472,.0795630068],
                'flat':[0,.0781256706,.0410046466],'toe':[sign*.0022510723,.1439239532,.0052401926]},
            'stance_keys':[[0,0],[.15625,0],[.3125,1],[.46875,1],[.625,1],[.78125,2],[.9375,2],[1,2]]}
    good=out/'old-move-reviewed-sole.diagnostic.project.json'
    good.write_text(json.dumps(positive,indent=2,ensure_ascii=False)+'\n')
    bad=out/'old-move-reviewed-sole.stale-move-negative.project.json'
    negative=copy.deepcopy(positive)
    negative['character']['locomotion']['walk_support']['left']['contact_pivot']['move_sha256']='0'*64
    bad.write_text(json.dumps(negative,indent=2,ensure_ascii=False)+'\n')
    restored=copy.deepcopy(positive);restored['character']['locomotion']['walk_support']=loc['walk_support']
    if restored!=doc:raise ValueError("diagnostic modified more than explicit walk support")
    after=inventory(out)
    for p in (good,bad):after.pop(p.name)
    if before!=after or before!=inventory(source.parent):raise ValueError("unexpected source or clone dependency mutation")
    receipt={'schema':'fate.reviewed-sole-old-move-diagnostic.v1','source_project_sha256':sha(source),'body_sha256':body,
             'move_sha256':EXPECTED_OLD_MOVE,'diagnostic_project_sha256':sha(good),'stale_move_negative_sha256':sha(bad),
             'unchanged_source_files':len(before),'only_change':'walk support legacy offset replaced by existing reviewed pivot and windows',
             'actual_runtime_run':False,'motion_admitted':False,'artist_approved':False}
    print(json.dumps(receipt,indent=2))

if __name__=='__main__':main(*sys.argv[1:])
