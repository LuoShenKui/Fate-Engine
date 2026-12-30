"""Exact existing binder correspondence for applied artist wrap or fringe study.
No implicit source UV inference, signed profile, final art acceptance.
"""
import bpy,sys,json,hashlib
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from prove_original_dcc_uv0 import source_uv_snapshot,baked_triangles,prove
study,out=map(Path,sys.argv[sys.argv.index('--')+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,message):
    if not ok:raise ValueError(message)
receipt=json.loads((study/'study-receipt.json').read_text())
contact=json.loads((study/'contact-review.json').read_text())
applied=study/'applied-study.blend';glb=study/'candidate.glb'
kinds={'unsigned_unaccepted_artist_wrap_shell_study':('artist_hair_wrap_contact_review','Fate_Hair_BackSideShell_Study'),
       'unsigned_unaccepted_artist_fringe_study':('artist_fringe_contact_review','Fate_Hair_AsymmetricFringe_Study')}
need(kinds.get(receipt['kind'])==(contact['kind'],receipt['new_hair_node']) and not receipt['signed_runtime'] and
     contact['full_hair_contact_gate'] and receipt['study_glb_sha256']==contact['study_glb_sha256']==sha(glb) and
     receipt['applied_blend_sha256']==sha(applied),'Exact actual contact-passed unsigned study required')
need(not out.exists() and not out.is_symlink(),'Choose new proof receipt')
bpy.ops.wm.open_mainfile(filepath=str(applied),use_scripts=False)
name=receipt['new_hair_node'];obj=bpy.data.objects[name]
need(obj.type=='MESH' and len(obj.data.materials)==1 and obj.data.materials[0].name==receipt['canonical_material'],
     'Exact original HairBase role required')
s=source_uv_snapshot(obj);b=baked_triangles(obj,s)
r=prove(glb.read_bytes(),[{'source_object':name,'export_node':name,'material_role':'HairBase',
    'canonical_material':receipt['canonical_material']}],[(s,b)])
need(r['meshes'][0]['status']=='verified','Applied study actual UV0 oriented triangle correspondence failed')
r['source_applied_blend_sha256']=sha(applied);r['contact_receipt_sha256']=sha(study/'contact-review.json')
r['scope']='Actual unsigned study source-to-GLB UV0 correspondence; no artist approval'
r['visual_accepted']=False;r['signed_runtime']=False
with out.open('x')as f:json.dump(r,f,indent=2);f.write('\n')
print('Actual matched UV0 oriented triangles:',r['meshes'][0]['source_triangle_count'],
      'split source vertices:',r['meshes'][0]['split_source_vertex_count'])
