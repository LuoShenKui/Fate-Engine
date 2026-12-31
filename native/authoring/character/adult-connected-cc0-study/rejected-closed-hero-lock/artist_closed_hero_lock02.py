"""Single artist-authored primary 3D lock pilot, NOT a hairstyle.
Use unchanged canonical closed volume construction, explicit editable wire rings.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
source,module,out=map(Path,sys.argv[sys.argv.index('--')+1:]);out.mkdir(exist_ok=False)
sys.path.insert(0,str(module));import fate_hair_plate as hp;import fate_hair_volume_lock as hv
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(source)=='383173754c98522954c7320c96f5eb04a1f820b673562aa0a277918a30a59056'
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);s=bpy.context.scene
body=s.objects['Fate_Artist_CC0_Adult_ConnectedBody_Draft'];eyes=[s.objects['Fate_Artist_CC0_Eye_'+side+'_Draft']for side in ('L','R')]
def source_digest():
 return hp.digest([dict(name=o.name,matrix=hp.mat(o),materials=[(m.name)for m in o.data.materials],material_index=[p.material_index for p in o.data.polygons],faces=[list(p.vertices)for p in o.data.polygons],uv={u.name:[list(v.uv)for v in u.data]for u in o.data.uv_layers},keys={k.name:dict(value=k.value,coords=[list(v.co)for v in k.data])for k in o.data.shape_keys.key_blocks})for o in [body]+eyes])
before=source_digest()
def evaluated(o):
 e=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=e.to_mesh();m.calc_loop_triangles()
 result=([e.matrix_world@v.co for v in m.vertices],[tuple(p.vertices)for p in m.loop_triangles]);e.to_mesh_clear();return result
v,t=evaluated(body);body_tree=BVHTree.FromPolygons(v,t,all_triangles=True);eye_trees=[BVHTree.FromPolygons(*evaluated(o),all_triangles=True)for o in eyes]
# Explicit static scalp witness formed from exact evaluated neutral head triangles.
# No projection/fitting/alteration of original body or face.
source_tris=[(i,p)for i,p in enumerate(t) if min(v[i].z for i in p)>1.48]
used=sorted({i for _,p in source_tris for i in p});remap={i:k for k,i in enumerate(used)}
sv=[v[i]for i in used];st=[tuple(remap[i]for i in p)for _,p in source_tris]
sm=bpy.data.meshes.new('ExactNeutralScalpWitness');sm.from_pydata(sv,[],st);sm.update();scalp=bpy.data.objects.new('ExactNeutralScalpWitness',sm);s.collection.objects.link(scalp);scalp.hide_render=True;scalp.hide_set(True)
tree=BVHTree.FromPolygons(sv,st,all_triangles=True)
hp.register();hv.register();s.fate_hair_scalp=scalp;s.fate_hair_root_tolerance=.007
# The artist chooses an asymmetrical right-front crown root and a leftward,
# broad, forward-sweeping arc. Width/depth are independently authored in
# metres at each explicit planar section; no primary-shell projection.
target=Vector((.018,-.105,1.635));rn,normal,tri,gap=tree.find_nearest(target);root=rn+normal*.003
# Root is intentionally narrow, then genuine wide convex cross sections carry
# primary volume. Tapered but closed at a small end near the side jaw.
rows=[
 (tuple(root), .006,.003,(1,0,0)),
 ((.014,-.111,1.635), .010,.005,(.85,.40,.38)),
 ((.002,-.126,1.639), .018,.007,(.63,.42,.65)),
 ((-.014,-.143,1.628), .024,.008,(.54,.22,.82)),
 ((-.034,-.151,1.608), .026,.008,(.47,.05,.88)),
 ((-.054,-.150,1.584), .024,.008,(-.65,-.70,.35)),
 ((-.075,-.142,1.555), .021,.0075,(.72,.10,.68)),
 ((-.092,-.128,1.528), .019,.007,(.72,.42,.55)),
 ((-.099,-.102,1.500), .017,.006,(.30,.87,.27)),
 ((-.096,-.080,1.475), .014,.005,(.10,.96,.25)),
 ((-.088,-.067,1.450), .009,.004,(.0,.95,.31)),
 ((-.079,-.064,1.434), .003,.0015,(.0,.95,.31)),
 ((-.077,-.065,1.427), .0015,.0009,(.0,.95,.31))]
cent=[Vector(r[0])for r in rows];seg=[(b-a).normalized()for a,b in zip(cent,cent[1:])];tan=[seg[0]]+[(a+b).normalized()for a,b in zip(seg,seg[1:])]+[seg[-1]]
verts=[];edges=[];n=12;recent=None;frames=[]
for i,(row,tangent,c) in enumerate(zip(rows,tan,cent)):
 _,w,d,axis=row;x=Vector(axis);x=(x-tangent*x.dot(tangent)).normalized()
 if recent is not None and x.dot(recent)<0:x.negate()
 recent=x;y=tangent.cross(x).normalized()
 for k in range(n):
  a=math.tau*k/n
  p=c+x*(w*math.cos(a))+y*(d*math.sin(a));verts.append(p);edges.append((i*n+k,i*n+(k+1)%n))
 frames.append(dict(width_radius_m=w,depth_radius_m=d,width_axis=list(x),depth_axis=list(y)))
mat=bpy.data.materials.new('Artist_HeroSweep_Primary_Hair_Draft');mat['FateHairRole']='HairBase';mat.diffuse_color=(.105,.046,.032,1)
mesh=bpy.data.meshes.new('HeroSweep_Editable_ClosedRings');mesh.from_pydata(verts,edges,[]);mesh.update();mesh.materials.append(mat)
guide=bpy.data.objects.new('HeroSweep_Editable_ClosedRings',mesh);s.collection.objects.link(guide);guide[hv.SOURCE]=hv.VERSION;guide.hide_render=True
for i in range(len(rows)):guide.vertex_groups.new(name=f'{hv.SECTION}{i:03d}').add(list(range(i*n,(i+1)*n)),1,'REPLACE')
guide.vertex_groups.new(name=hv.SEAM).add([i*n for i in range(len(rows))],1,'REPLACE');bpy.context.view_layer.update()
receipt=dict(source_sha256=sha(source),source_body_eye_digest=before,canonical_tool_sha256=sha(module/'fate_hair_volume_lock.py'),neutral_snapshot_sha256=hp.mesh_snapshot(scalp)[2],scalp_source_triangle_count=len(source_tris),scalp_source_vertices=len(used),root_target=list(target),root_actual_source_triangle=source_tris[tri][0],ring_frames=frames,ring_center_rows=rows,art_accepted=False,runtime_accepted=False)
try:
 o=hv.build_preview(s,guide,s.collection);o.name='Artist_HeroSweep_Primary_Volume_Draft';guide.hide_set(True);bpy.context.view_layer.update()
 r=hv.review(s,o);ov,ot=evaluated(o);bt=BVHTree.FromPolygons(ov,ot,all_triangles=True);contacts=bt.overlap(body_tree)
 # No actual main body contact outside declared first interval/root cap.
 # Distinguish tool-verified root ownership from actual whole body contact.
 active=[(i,j)for i,j in contacts if not all(k<n*2 or k==len(ov)-2 for k in ot[i])]
 eye_contacts=[len(bt.overlap(e))for e in eye_trees]
 receipt.update(review=r,actual_whole_body_contacts=len(contacts),actual_nonroot_body_contacts=len(active),actual_eye_contacts=eye_contacts,strict_source_gate_pass=not active and not any(eye_contacts),preview=o.name)
 for p in o.data.polygons:p.use_smooth=True
except ValueError as e:
 receipt.update(strict_source_gate_pass=False,failure=str(e));print('CLOSED TOOL REJECTED',e)
assert before==source_digest() and sha(source)==receipt['source_sha256']
path=out/'Fate-Artist-HeroSweep-ClosedVolume02-DRAFT.blend';bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True);receipt.update(blend_sha256=sha(path),source_unchanged=True)
(out/'receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps({k:v for k,v in receipt.items()if k not in ('ring_frames','ring_center_rows')},indent=2))
