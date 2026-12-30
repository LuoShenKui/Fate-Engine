"""Read actual artist DCC semantic geometry; never export GLB or modify Blend.
Blender background: --python SCRIPT -- STUDY RECEIPT_SHA POSE_SHA NEW_WITNESS.
Witness is owner-private geometric evidence, not product art/signature.
"""
import bpy,sys,json,hashlib,math,struct
from pathlib import Path

args=sys.argv[sys.argv.index('--')+1:];study=Path(args[0]);receipt_sha=args[1];pose_sha=args[2];out=Path(args[3]);assert len(args)==4
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)

def native(v):return [float(v[0]),float(v[2]),-float(v[1])]
def f32(x):return struct.unpack('<f',struct.pack('<f',x))[0]
receipt=study/'sewn-study-receipt.json';pose=study/'extended-pose-review.json';blend=study/'artist-sewn-continuous.blend'
need(sha(receipt)==receipt_sha and sha(pose)==pose_sha,'Exact reviewed source and independent pose receipt hashes required')
r=json.loads(receipt.read_bytes());p=json.loads(pose.read_bytes())
need(r['kind']=='unsigned_artist_sewn_original_v3_source_study' and p['kind']=='actual_original_v3_sewn_source_pose_review' and
     p['full_sewn_source_gate'] is True and p['extended_executed'] is True and p['extended_failures']==0 and
     r['editable_blender_sha256']==p['editable_blender_sha256']==sha(blend) and r['source_glb_sha256']==p['source_glb_sha256'] and
     not any((r['signed_runtime'],r['native_bound'],r['visual_accepted'],p['signed_runtime'],p['visual_accepted'])),'Exact unaccepted full source diagnostic only')
need(not out.exists() and not out.is_symlink() and out.parent.is_dir() and not out.resolve().is_relative_to(study.resolve()),'Fresh private witness outside artist study required')
bpy.ops.wm.open_mainfile(filepath=str(blend),use_scripts=False)
rig=bpy.data.objects['Fate_HeadRig_v01'];cont=bpy.data.objects[r['continuous_node']]
need(rig.type=='ARMATURE' and cont.type=='MESH','Actual original rig/continuous source not found')
roles={}
for role,desc in r['semantic_pieces'].items():
    o=bpy.data.objects[desc['node']];m=o.data;need(o.type=='MESH' and o.parent==rig and len(m.materials)==1 and len(m.uv_layers)==1 and m.shape_keys,'Expected actual named one-material semantic piece')
    # Author recipe writes object identity in common world/rig space.
    need(all(abs(o.matrix_world[i][j]-float(i==j))<=1e-7 for i in range(4)for j in range(4)),'Nonidentity semantic object frame')
    need(len(o.modifiers)==1 and o.modifiers[0].type=='ARMATURE' and o.modifiers[0].object==rig,'Unexpected semantic modifiers')
    m.calc_loop_triangles();ids=[q.value for q in m.attributes['ART_SewnGlobalVertex'].data]
    need(ids==desc['global_vertex_ids'] and len(m.loop_triangles)==desc['triangle_count'],'Actual source ownership/triangle count mismatch')
    keys=list(m.shape_keys.key_blocks.keys());need(keys==['Basis']+desc['shape_keys'],'Actual source target inventory mismatch')
    v=[]
    for i,x in enumerate(m.vertices):
        basis=m.shape_keys.key_blocks[0].data[i].co
        need(tuple(basis)==tuple(x.co),'Nonneutral source geometry')
        w={o.vertex_groups[g.group].name:g.weight for g in x.groups if g.weight>0}
        need(w and len(w)<=4 and abs(sum(w.values())-1)<1e-5 and all(rig.data.bones.get(b) for b in w),'Invalid actual source semantic weight')
        v.append({'position':native(basis),'weights':w,'targets':{k:native(m.shape_keys.key_blocks[k].data[i].co-basis)for k in keys[1:]}})
    tris=[]
    for t in m.loop_triangles:
        tri=[]
        for vi,li in zip(t.vertices,t.loops):
            uv=m.uv_layers.active.data[li].uv
            tri.append({'local':vi,'uv':[float(uv.x),f32(1.-uv.y)],'normal':native(m.corner_normals[li].vector)})
        tris.append(tri)
    roles[role]={'node':o.name,'material':m.materials[0].name,'global_vertex_ids':ids,'shape_keys':keys[1:],'vertices':v,'triangles':tris}
need(sha(blend)==r['editable_blender_sha256'] and sha(receipt)==receipt_sha and sha(pose)==pose_sha,'Actual source changed while reading')
record={'schema':1,'kind':'fate.original.sewn_source_export_witness.v1','source_glb_sha256':r['source_glb_sha256'],'source_blend_sha256':sha(blend),'source_study_receipt_sha256':receipt_sha,'source_pose_receipt_sha256':pose_sha,'coordinate_space':'gltf_y_up_x_z_minus_y','roles':roles,'native_bound':False,'signed_runtime':False,'visual_accepted':False}
with out.open('x')as f:json.dump(record,f,separators=(',',':'),allow_nan=False);f.write('\n')
print('Actual source-only semantic corner witness',[(k,len(v['vertices']),len(v['triangles']))for k,v in roles.items()],sha(out))
