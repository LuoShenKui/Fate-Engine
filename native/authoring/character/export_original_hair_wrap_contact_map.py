"""Map exact hair-wrap/fringe artist root group and adjacency into actual GLB UV-split vertices.
This does not prove runtime poses or sign an asset. Use same verified UV0
oriented triangle correspondence, not coordinate weld heuristics or old IDs.
"""
import bpy,sys,json,hashlib,struct
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from preflight_original_dcc_glb import GLB
from prove_original_dcc_uv0 import source_uv_snapshot,baked_triangles,runtime_stream,match_layer,xyz_uv,cyclic_key
study,uv_receipt,out=map(Path,sys.argv[sys.argv.index('--')+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)
r=json.loads((study/'study-receipt.json').read_text());c=json.loads((study/'contact-review.json').read_text());uv=json.loads(uv_receipt.read_text());g=study/'candidate.glb';b=study/'applied-study.blend'
kinds={'unsigned_unaccepted_artist_wrap_shell_study':('artist_hair_wrap_contact_review','Fate_Hair_BackSideShell_Study'),
       'unsigned_unaccepted_artist_fringe_study':('artist_fringe_contact_review','Fate_Hair_AsymmetricFringe_Study')}
need(kinds.get(r['kind'])==(c['kind'],r['new_hair_node']) and c['full_hair_contact_gate'] and not r['signed_runtime'] and r['study_glb_sha256']==c['study_glb_sha256']==uv['glb_sha256']==sha(g) and r['applied_blend_sha256']==uv['source_applied_blend_sha256']==sha(b) and uv['contact_receipt_sha256']==sha(study/'contact-review.json'),'Exact contact-passed and UV0-proved source required')
need(not out.exists() and not out.is_symlink(),'Choose new contact map receipt')
bpy.ops.wm.open_mainfile(filepath=str(b),use_scripts=False);obj=bpy.data.objects[r['new_hair_node']];s=source_uv_snapshot(obj);bt=baked_triangles(obj,s);st=runtime_stream(GLB(g.read_bytes()),obj.name,r['canonical_material']);proof=uv['meshes'][0]
need(proof['status']=='verified' and proof['export_node']==obj.name and proof['canonical_material']==r['canonical_material'] and proof['neutral_geometry_sha256']==s['neutral_geometry_sha256'], 'Exact existing role/UV proof required')
layer=next(x for x in s['layers']if x['uv_layer']==proof['uv_layer']);replay=match_layer(layer,bt,st);need(all(replay[k]==proof[k]for k in replay),'UV0 correspondence replay mismatch')
# Actual per-corner map from same oriented triangle proof, checking total
# coverage and unique source vertex for each exported vertex independently.
info,rc,rt=st;src={}
for loops in bt['triangles']:
    xyz=[xyz_uv(bt['positions'][bt['loops'][i]],layer['coords'][i])for i in loops];src[cyclic_key(xyz)]=(loops,xyz)
export_to_source=[None]*len(rc);pairs=[]
for tri in rt:
    xyz=[rc[i]for i in tri];loops,expected=src[cyclic_key(xyz)];matched=tuple(tri[xyz.index(q)]for q in expected);pairs.append((tuple(loops),matched))
    for loop,export in zip(loops,matched):
        source=bt['loops'][loop];need(export_to_source[export]in (None,source),'Ambiguous export-to-source vertex correspondence');export_to_source[export]=source
need(None not in export_to_source and len(set(export_to_source))==len(bt['positions']),'Incomplete source/export adjacency map')
h=hashlib.sha256(struct.pack('>I',len(pairs)))
for loops,indices in sorted(pairs):h.update(struct.pack('>6I',*loops,*indices))
need(h.hexdigest()==proof['triangle_correspondence_sha256'],'Exact triangle map digest mismatch')
root=obj.vertex_groups['ART_HairRoot_Inner'];roots=[v.index for v in obj.data.vertices if any(x.group==root.index and x.weight>.99 for x in v.groups)];need(len(roots)==c['topology']['root_vertices'],'Authored root selection changed')
# Native checker treats two GLB UV seams as adjacent only when this mapping
# says their source vertex is the same. Cap is the only root-exempt role;
# the exact existing independent wrap contact gate permits the same
# artist root in Head-local vertical coordinate (root strip min - 50mm).
result={'version':1,'kind':'fate.original.hair-wrap-contact-map.v1','source_blend_sha256':sha(b),'study_glb_sha256':sha(g),'contact_receipt_sha256':sha(study/'contact-review.json'),'uv0_receipt_sha256':sha(uv_receipt),'canonical_material':r['canonical_material'],'export_node':obj.name,'export_stream_sha256':info['export_stream_sha256'],'triangle_correspondence_sha256':h.hexdigest(),'source_vertex_count':len(bt['positions']),'export_vertex_count':len(rc),'source_root_vertices':roots,'export_root_vertices':[i for i,j in enumerate(export_to_source)if j in roots],'export_to_source_vertex':export_to_source,'root_local_boundary_m':.05,'scope':'Exact authored source root group and vertex equivalence; no actual runtime pose or visual approval','visual_accepted':False,'signed_runtime':False}
if r['kind']=='unsigned_unaccepted_artist_fringe_study':
    # F02 uses actual root-neighbor Euclidean distance, not old wrap's
    # Head-local vertical zone. Never inherit a different hair role gate.
    result['kind']='fate.original.fringe-contact-map.v1'
    del result['root_local_boundary_m']
    result['root_contact_policy']='cap_only_all_triangle_vertices_near_artist_root_points'
    result['root_distance_m']=.015
with out.open('x')as f:json.dump(result,f,indent=2);f.write('\n')
print('Exact authored roots/source/export:',len(roots),len(result['export_root_vertices']),len(bt['positions']),len(rc))
