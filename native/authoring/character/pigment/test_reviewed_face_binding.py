#!/usr/bin/env python3
"""Opt-in integration: actual synthetic B05 Studio source, binder receipt,
signed editable Project fixture and native revision CLI. No real artist assets."""
import copy
import json
from pathlib import Path
import shutil
import subprocess
import sys
from tempfile import TemporaryDirectory
from types import SimpleNamespace

import assemble_pigment_bundle as A
import review_face_field_binding as B


def expect_reject(fn,diagnostic):
    try:fn()
    except (ValueError,KeyError,OSError) as e:
        assert diagnostic.lower() in str(e).lower(),(diagnostic,str(e));return
    raise AssertionError('Unexpected acceptance: '+diagnostic)


def test(root,blender,source,bound,project,cli):
    draft=root/'draft';resources=root/'resources';review=root/'review.json';output=root/'candidate'
    subprocess.run([str(blender),'-b',str(source),'--disable-autoexec','-t','2','--python-exit-code','2',
        '--python',str(Path(__file__).with_name('test_reviewed_face_blender.py')),'--',str(draft)],check=True,timeout=90)
    draft_sha=A.sha((draft/'pigment-manifest.json').read_bytes())
    A.run(draft,resources,draft_sha)
    binder=(bound/'receipt.json').read_bytes()
    a=SimpleNamespace(command='review',draft=draft,draft_sha256=draft_sha,resources=resources,
        resource_sha256=A.sha((resources/'material-resource-manifest.json').read_bytes()),bound=bound,binder_sha256=A.sha(binder),
        project=project,native_cli=cli,review_file=review,output=output,approve_review_sha256=None)
    groups=A.load_reviewed_bundle(draft,draft_sha)
    raw=(bound/'character.glb').read_bytes();receipt=B.document(binder);node='Fate_Head_Base_v01'
    assert B.verify_uv(raw,receipt,groups[node],node)['status']=='verified'
    for key,value in [('uv_topology_sha256','0'*64),('neutral_geometry_sha256','0'*64),('material_role','EyeSurface'),
                      ('source_object','OtherArtistFace'),('status','unverified'),('uv_layer','DifferentUV'),
                      ('canonical_material','IncorrectFace')]:
        mutated=copy.deepcopy(receipt);mutated['uv0_correspondence']['meshes'][0][key]=value
        expect_reject(lambda:B.verify_uv(raw,mutated,groups[node],node),'does not match binder')
    for key,value,diagnostic in [('export_stream_sha256','0'*64,'stream is not the verified'),('glb_material_index',0,'Face slot is shared'),
                                 ('source_corner_count',99,'counts disagree')]:
        mutated=copy.deepcopy(receipt);mutated['uv0_correspondence']['meshes'][0][key]=value
        expect_reject(lambda:B.verify_uv(raw,mutated,groups[node],node),diagnostic)
    expect_reject(lambda:B.verify_uv(raw[:-1]+bytes([raw[-1]^1]),receipt,groups[node],node),'digest')
    # Mutated original pixels (even a valid PNG) cannot pass reviewed input.
    changed=root/'changed';shutil.copytree(draft,changed)
    manifest=B.document((changed/'pigment-manifest.json').read_bytes());m=manifest['maps'][0]
    original=changed/m['path'];orig=original.read_bytes()
    replacement=A.encode_png(m['width'],m['height'],0,bytes([7])*(m['width']*m['height']))
    original.write_bytes(replacement);m['sha256']=A.sha(replacement)
    (changed/'pigment-manifest.json').write_bytes(A.json_bytes(manifest))
    expect_reject(lambda:A.load_reviewed_bundle(changed,A.sha((changed/'pigment-manifest.json').read_bytes())),'pixels disagree with review')
    # Missing reviewed face channel fails even when manifest/file hashes align.
    original.unlink();manifest['maps'].pop(0)
    (changed/'pigment-manifest.json').write_bytes(A.json_bytes(manifest))
    expect_reject(lambda:A.assemble(A.load_reviewed_bundle(changed,A.sha((changed/'pigment-manifest.json').read_bytes())),
                                   A.sha((changed/'pigment-manifest.json').read_bytes())),'Incomplete')
    # Tamper the assembled resource receipt or bytes; original draft is still intact.
    changed_res=root/'changed-resources';shutil.copytree(resources,changed_res)
    p=changed_res/'material-resource-manifest.json';j=B.document(p.read_bytes());j['uv0_verified']=True;p.write_bytes(A.json_bytes(j))
    aa=copy.copy(a);aa.resources=changed_res;aa.resource_sha256=A.sha(p.read_bytes())
    expect_reject(lambda:B.inspect(aa),'not exact deterministic reassembly')
    aa=copy.copy(a);aa.binder_sha256='0'*64
    expect_reject(lambda:B.inspect(aa),'Approved input SHA-256 mismatch')
    aa=copy.copy(a);aa.draft_sha256='0'*64
    expect_reject(lambda:B.inspect(aa),'Draft manifest SHA-256 mismatch')
    # True native review and candidate revision, preserving all original
    # descriptor/asset/profile bytes and all unrelated material controls.
    d0=B.document(project.read_bytes());profile=project.parent/d0['character']['material_profile']['path']
    snapshot={p:A.sha(p.read_bytes()) for p in (project,profile,source,bound/'character.glb',bound/'receipt.json')}
    review_data=B.run(a);assert not review_data['signed_runtime_materials']
    a.command='apply';a.approve_review_sha256='0'*64
    expect_reject(lambda:B.run(a),'approval is missing or stale');assert not output.exists()
    a.approve_review_sha256=review_data['approval_sha256'];done=B.run(a)
    assert done['uv0_verified'] and done['signed_runtime_materials'] and done['native_loader_verified'] and not done['visual_accepted']
    assert all(A.sha(p.read_bytes())==h for p,h in snapshot.items())
    candidate=output/done['native_candidate']['project_filename'];d1=B.document(candidate.read_bytes())
    new_profile=output/d1['character']['material_profile']['path']
    old=B.document(profile.read_bytes());new=B.document(new_profile.read_bytes())
    assert new['materials']['Fate_Head_Skin']['face_field']['sha256']==review_data['resource']['sha256']
    for k in ('png','sha256'):old['materials']['Fate_Head_Skin']['face_field'][k]=new['materials']['Fate_Head_Skin']['face_field'][k]
    assert old==new
    d0['character']['material_profile']=d1['character']['material_profile'];assert d0==d1
    print('Actual synthetic Studio -> reviewed map assembly -> bound GLB UV0 -> native signed candidate, all protected inputs unchanged.')
    print('Explicit stale approval, wrong source/UV/role/stream/primitive/count/GLB/manifest/pixels/missing channel negatives passed.')


if __name__=='__main__':
    if len(sys.argv)!=6:raise SystemExit('Usage: test_reviewed_face_binding.py BLENDER SYNTHETIC_SOURCE.blend SYNTHETIC_BOUND_DIR SYNTHETIC_EDITABLE.project.json NATIVE_CLI')
    with TemporaryDirectory(prefix='fate-synthetic-face-') as path:
        test(Path(path),*map(lambda p:Path(p).resolve(strict=True),sys.argv[1:]))
