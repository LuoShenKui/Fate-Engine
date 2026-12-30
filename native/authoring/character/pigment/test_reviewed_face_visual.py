#!/usr/bin/env python3
"""Opt-in original full-head technical art visual regression; fixture-only.
Requires pinned B05 original .blend and synthetic signed editable B05 source
from the existing physical archive proof. No real artist approval or publish.
"""
import argparse,json,shutil,subprocess
from pathlib import Path
from types import SimpleNamespace
import numpy as np
from PIL import Image
import assemble_pigment_bundle as A
import review_face_field_binding as B

AUTH=Path(__file__).resolve().parent.parent
B05='013d29baf715690bb26f1de9eb8f277ed723b64ed44ddd41f54fee23acc91f6e'
SYNTHETIC_GLB='7ab06cbdf76d95139f6e6dfef1620ea193b90f9c766c30226f9d64e8770e68e4'

def run(*args,timeout=240):
    subprocess.run([str(x) for x in args],check=True,timeout=timeout)

def read(p):return json.loads(p.read_text())
def write(p,v):p.write_text(json.dumps(v,indent=2)+'\n')
def digest(p):return A.sha(p.read_bytes())

def main(args):
    root=args.output.resolve();source=args.synthetic_project.resolve()
    # Deliberate restriction: never auto-approve a user Project. Only the exact
    # independently generated fixture actor and original neutral B05 archive.
    assert digest(args.template)==B05
    src=read(source);man=source.parent/src['character']['asset_manifest'];manifest=read(man)
    assert manifest['runtime']['sha256']==digest(man.parent/manifest['runtime']['entry'])==SYNTHETIC_GLB
    assert manifest['asset']['id'].startswith('fate.character.original.dcc.fixture.')
    assert manifest['license']['id']=='Fate-Internal-Original' and not manifest['license']['redistribution']
    assert not root.exists() and not root.is_relative_to(source.parent.resolve())
    root.mkdir()
    helper=Path(__file__).with_name('test_full_head_visual_blender.py')
    run(args.blender,'-b',args.template,'--disable-autoexec','-t',2,'--python-exit-code',2,'--python',helper,'--','extract',root)
    run(args.blender,'-b','-t',2,'--disable-autoexec','--python-exit-code',2,'--python',AUTH/'bind_original_dcc_head.py',
        '--',args.template,root/'head-source-rest.blend',root/'mapping.json',root/'bound')
    binding=read(root/'bound/receipt.json')['uv0_correspondence']['meshes'][0]
    assert binding['status']=='verified' and binding['export_vertex_count']==2502 and binding['export_triangle_count']==4952
    # Isolated baseline fixture: exact original R/G values and zero B; only
    # the candidate diagnostic B changes. Both use same signed paint settings.
    edit=root/'editable';shutil.copytree(source.parent,edit);project=edit/source.name
    j=read(project);j['character'].pop('facial_presentation',None)
    man=edit/j['character']['asset_manifest'];m=read(man)
    raw=(root/'bound/character.glb').read_bytes();glb=A.sha(raw)
    (man.parent/m['runtime']['entry']).write_bytes(raw);m['runtime']['sha256']=glb
    m['asset']['id']='fate.character.original.dcc.visualfixture.'+glb[:16]
    m['asset']['name']='Original full-head synthetic pigment visual fixture'
    m['provenance']['source']='Original B05 full head rest-space rebind; synthetic pigment test only';write(man,m)
    profile=edit/j['character']['material_profile']['path'];pr=read(profile);field=pr['materials']['Fate_Head_Skin']['face_field']
    old=np.asarray(Image.open(profile.parent/field['png']));assert old.shape==(512,512,4) and np.all(old[:,:,2]==0) and np.all(old[:,:,3]==255)
    field['painted_shadow']={'strength':.32,'tint_linear':[.55,.08,.15]};write(profile,pr)
    j['character']['material_profile']['sha256']=digest(profile);write(project,j)
    v,u=np.meshgrid(np.linspace(0,1,512),np.linspace(0,1,512),indexing='ij')
    b=np.uint8(np.rint(220*np.clip(1-(((u-.52)/.32)**2+((v-.48)/.32)**2),0,1)))
    np.save(root/'reviewed-rgb-fixture.npy',np.stack([old[:,:,0],old[:,:,1],b],axis=2))
    run(args.blender,'-b',root/'head-source-rest.blend','--disable-autoexec','-t',2,'--python-exit-code',2,'--python',helper,'--','paint',root)
    draft=root/'draft';resources=root/'resources';ds=digest(draft/'pigment-manifest.json')
    receipt=A.run(draft,resources,ds);resource=resources/receipt['resources'][0]['path']
    pix=np.asarray(Image.open(resource));assert np.array_equal(pix[:,:,:2],old[:,:,:2]) and np.array_equal(pix[:,:,2],b)
    a=SimpleNamespace(command='review',draft=draft,draft_sha256=ds,resources=resources,
        resource_sha256=digest(resources/'material-resource-manifest.json'),bound=root/'bound',
        binder_sha256=digest(root/'bound/receipt.json'),project=project,native_cli=args.native_cli,
        review_file=root/'review.json',approve_review_sha256=None,output=root/'candidate')
    source_sha=digest(project);orig_profile=digest(profile);review=B.run(a)
    # Approval here is only for the pinned synthetic visual fixture.
    a.command='apply';a.approve_review_sha256=review['approval_sha256'];done=B.run(a)
    assert done['signed_runtime_materials'] and done['native_loader_verified'] and not done['visual_accepted']
    assert digest(project)==source_sha and digest(profile)==orig_profile
    candidate=a.output/done['native_candidate']['project_filename'];d=read(candidate)
    candidate_profile=a.output/d['character']['material_profile']['path']
    old_profile=read(profile);new_profile=read(candidate_profile)
    old_f=old_profile['materials']['Fate_Head_Skin']['face_field'];new_f=new_profile['materials']['Fate_Head_Skin']['face_field']
    old_f['png']=new_f['png'];old_f['sha256']=new_f['sha256'];assert old_profile==new_profile
    # Use the actual existing native renderer and its modern Fidelity harness,
    # not screenshots generated from an art concept or a different engine.
    run(args.render_test,project,'--reviewed-face-field',candidate,root/'raw-visual-proof',timeout=300)
    print('Full-head reviewed original native mask changed visual pixels only in its approved material role.')

if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for name in ('blender','template','synthetic-project','native-cli','render-test','output'):p.add_argument('--'+name,type=Path,required=True)
    main(p.parse_args())
