"""Two adjacent independent artist closed primary volumes on diagnostic Primary02.
No original skin changes; no inherited hair, no auto-created full hairstyle.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
source,module,out=map(Path,sys.argv[sys.argv.index('--')+1:]);out.mkdir(exist_ok=False)
sys.path.insert(0,str(module));sys.path.insert(0,str(Path(__file__).parent))
import fate_hair_plate as hp
import fate_hair_volume_lock as hv
from plan_rows import PLAN
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
assert sha(source)=='19412a00e16089b66693aabe66a16edcccc43464d617102c262014600b9bf206'
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);s=bpy.context.scene
body=s.objects['Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft']
assert [o for o in s.objects if o.type=='MESH']==[body]
def source_digest():
 return hp.digest(dict(name=body.name,matrix=hp.mat(body),materials=[m.name for m in body.data.materials],material_indices=[p.material_index for p in body.data.polygons],verts=[list(v.co)for v in body.data.vertices],faces=[list(p.vertices)for p in body.data.polygons],uv={u.name:[list(l.uv)for l in u.data]for u in body.data.uv_layers},mods=[(m.name,m.type,m.show_viewport,m.show_render,getattr(m,'levels',None),getattr(m,'render_levels',None))for m in body.modifiers]))
before=source_digest()
def evaluated(o):
 e=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=e.to_mesh();m.calc_loop_triangles()
 result=([e.matrix_world@v.co for v in m.vertices],[tuple(p.vertices)for p in m.loop_triangles]);e.to_mesh_clear();return result
v,t=evaluated(body);body_tree=BVHTree.FromPolygons(v,t,all_triangles=True)
source_tris=[(i,p)for i,p in enumerate(t) if min(v[i].z for i in p)>1.48]
used=sorted({i for _,p in source_tris for i in p});remap={i:k for k,i in enumerate(used)}
sv=[v[i]for i in used];st=[tuple(remap[i]for i in p)for _,p in source_tris]
sm=bpy.data.meshes.new('ExactPrimary02ScalpWitness');sm.from_pydata(sv,[],st);sm.update();scalp=bpy.data.objects.new('ExactPrimary02ScalpWitness',sm);s.collection.objects.link(scalp);scalp.hide_render=True;scalp.hide_set(True)
tree=BVHTree.FromPolygons(sv,st,all_triangles=True);hp.register();hv.register();s.fate_hair_scalp=scalp;s.fate_hair_root_tolerance=.007
def bary(p,a,b,c):
 u=b-a;w=c-a;q=p-a;uu=u.dot(u);uw=u.dot(w);ww=w.dot(w);qu=q.dot(u);qw=q.dot(w);den=uu*ww-uw*uw
 if abs(den)<1e-24:return None
 i=(qu*ww-qw*uw)/den;j=(qw*uu-qu*uw)/den;return (1-i-j,i,j)
r=dict(source_sha256=sha(source),source_rejected_skin_support=True,source_skin_digest=before,canonical_tool_sha256=sha(module/'fate_hair_volume_lock.py'),neutral_snapshot_sha256=hp.mesh_snapshot(scalp)[2],source_scalp_triangle_count=len(st),source_scalp_vertex_count=len(sv),locks={},art_accepted=False,runtime_accepted=False)
# Root witness uses actual evaluated Primary02 source triangle and barycentric
# point, not proxy underlayer. Both roots distinct, close to actual scalp.
previews={};lock_geom={};n=16
for lock,plan in PLAN.items():
 p,normal,tri,gap=tree.find_nearest(Vector(plan['root_target']))
 coords=[sv[k]for k in st[tri]];old_bc=bary(p,*coords)
 # Native BVH point is float32, near the edge of a tiny evaluated scalp
 # triangle. Reconstruct a closed-triangle nearest point in Python double
 # precision from actual source vertices/target; keep original p as guide
 # root center input and require exact point agreement within 1 micrometre.
 # This repairs witness precision, not the actual artist shape.
 import math
 Q=[float(q) for q in plan['root_target']];V=[tuple(map(float,x))for x in coords]
 sub=lambda a,b:tuple(x-y for x,y in zip(a,b))
 dot=lambda a,b:math.fsum(x*y for x,y in zip(a,b))
 u=sub(V[1],V[0]);w=sub(V[2],V[0]);q=sub(Q,V[0])
 den=dot(u,u)*dot(w,w)-dot(u,w)**2;assert den>1e-24
 i=(dot(q,u)*dot(w,w)-dot(q,w)*dot(u,w))/den
 j=(dot(q,w)*dot(u,u)-dot(q,u)*dot(u,w))/den
 opts=[]
 if min(1-i-j,i,j)>=0:opts.append((1-i-j,i,j))
 for a,b in ((0,1),(1,2),(2,0)):
  e=sub(V[b],V[a]);f=min(1.,max(0.,dot(sub(Q,V[a]),e)/dot(e,e)))
  weights=[0.,0.,0.];weights[a]=1.-f;weights[b]=f;opts.append(tuple(weights))
 def reconstruct(weights):return tuple(math.fsum(V[k][d]*weights[k]for k in range(3))for d in range(3))
 bc=min(opts,key=lambda weights:math.dist(Q,reconstruct(weights)));rec=reconstruct(bc);distance=math.dist(rec,tuple(p))
 assert min(bc)>=0 and abs(sum(bc)-1)<1e-12 and distance<1e-6,(lock,old_bc,bc,distance)
 root=p+normal*.0012;root_witness=dict(zone=plan['zone'],source_triangle=source_tris[tri][0],source_vertex_ids=list(source_tris[tri][1]),barycentric=bc,actual_double_precision_surface_point=rec,original_bvh_surface_point=list(p),original_f32_barycentric=old_bc,bvh_witness_distance_m=distance,measured_normal=list(normal),actual_root_offset_from_original_bvh_m=.0012,root_center=list(root))
 rows=[(tuple(root),*plan['rows'][0][1:])]+plan['rows'][1:]
 cent=[Vector(x[0])for x in rows];seg=[(b-a).normalized()for a,b in zip(cent,cent[1:])];tan=[seg[0]]+[(a+b).normalized()for a,b in zip(seg,seg[1:])]+[seg[-1]]
 vert=[];edges=[];recent=None
 for i,(row,tangent,c) in enumerate(zip(rows,tan,cent)):
  _,w,d,axis=row;x=Vector(axis);x=(x-tangent*x.dot(tangent)).normalized()
  if recent is not None and x.dot(recent)<0:x.negate()
  recent=x;y=tangent.cross(x).normalized()
  for j in range(n):
   a=math.tau*j/n;vert.append(c+x*(w*math.cos(a))+y*(d*math.sin(a)));edges.append((i*n+j,i*n+(j+1)%n))
 # Same clay color intentionally; separate explicit material IDs.
 mat=bpy.data.materials.new(lock+'_PrimaryClay');mat['FateHairRole']='HairBase';mat.diffuse_color=(.22,.175,.145,1)
 mesh=bpy.data.meshes.new(lock+'_ClosedSections');mesh.from_pydata(vert,edges,[]);mesh.update();mesh.materials.append(mat)
 guide=bpy.data.objects.new(lock+'_EditableRootToTaper',mesh);s.collection.objects.link(guide);guide[hv.SOURCE]=hv.VERSION;guide.hide_render=True
 for i in range(len(rows)):guide.vertex_groups.new(name=f'{hv.SECTION}{i:03d}').add(list(range(i*n,(i+1)*n)),1,'REPLACE')
 guide.vertex_groups.new(name=hv.SEAM).add([i*n for i in range(len(rows))],1,'REPLACE');bpy.context.view_layer.update()
 lr=dict(root_witness=root_witness,artist_section_rows=rows)
 try:
  ob=hv.build_preview(s,guide,s.collection);ob.name=lock+'_PrimaryVolume_Draft';guide.hide_set(True);bpy.context.view_layer.update()
  review=hv.review(s,ob);ov,ot=evaluated(ob);bt=BVHTree.FromPolygons(ov,ot,all_triangles=True);body_pairs=bt.overlap(body_tree)
  # Exactly canonical root cap and first longitudinal interval only.
  root_cap=len(ov)-2
  def root_interval(ids):return all(k<2*n or k==root_cap for k in ids)
  nonroot=[(i,j)for i,j in body_pairs if not root_interval(ot[i])]
  lr.update(review=review,actual_body_contact_pairs=len(body_pairs),actual_nonroot_contact_pairs=len(nonroot),actual_root_contact_pairs=len(body_pairs)-len(nonroot),preview=ob.name,individual_strict_source_pass=not nonroot)
  previews[lock]=ob;lock_geom[lock]=(ov,ot,bt,root_cap)
  for q in ob.data.polygons:q.use_smooth=True
 except ValueError as e:
  lr.update(individual_strict_source_pass=False,failure=str(e));print(lock,'CLOSED TOOL REJECTED',e)
 r['locks'][lock]=lr

# For actual pair contacts, find actual triangle/plane intersection points.
# If unresolved/copanar or visible from any review view, fail closed.
# Allowed contact must involve the first root interval on both sources.
def intersection_points(a,b):
 pts=[]
 for A,B in ((a,b),(b,a)):
  q0,q1,q2=B;norm=(q1-q0).cross(q2-q0)
  if norm.length<1e-10:continue
  norm.normalize()
  for x,y in zip(A,A[1:]+A[:1]):
   d=(y-x).dot(norm)
   if abs(d)<1e-9:continue
   f=(q0-x).dot(norm)/d
   if not -1e-6<=f<=1+1e-6:continue
   q=x+(y-x)*f;bc=bary(q,q0,q1,q2)
   if bc and min(bc)>=-1e-5:pts.append(q)
 return pts
cams=[s.objects['Fate_Adult_Anatomy_'+name]for name in ('front','quarter','profile','rear')]
def rays_hidden(q,trees):
 verdict=[]
 for cam in cams:
  direction=cam.matrix_world.to_quaternion()@Vector((0,0,-1))
  origin=q-direction*.6
  hits=[T.ray_cast(origin,direction,.6)for T in trees]
  ds=[h[3] for h in hits if h[0] is not None]
  verdict.append(bool(ds and min(ds)<.5995))
 return verdict
if len(previews)==2:
 va,ta,A,cap_a=lock_geom['H01'];vb,tb,B,cap_b=lock_geom['H02'];pairs=A.overlap(B);hidden=0;unknown=0;outside_root=0;visible=0
 for ia,ib in pairs:
  root_pair=all(k<2*n or k==cap_a for k in ta[ia]) and all(k<2*n or k==cap_b for k in tb[ib])
  if not root_pair:outside_root+=1
  points=intersection_points([va[i]for i in ta[ia]],[vb[i]for i in tb[ib]])
  if not points:unknown+=1;continue
  if all(all(rays_hidden(q,[A,B,body_tree]))for q in points):hidden+=1
  else:visible+=1
 # Actual orthographic coarse projection overlap independent of mesh intersection.
 # Both closed lock trees; frontmost visible owners tested against actual skin.
 projection={}
 for cam in cams:
  direction=cam.matrix_world.to_quaternion()@Vector((0,0,-1));right=cam.matrix_world.to_quaternion()@Vector((1,0,0));up=cam.matrix_world.to_quaternion()@Vector((0,1,0));focus=cam.matrix_world.translation
  count=dict(union=0,projection_overlap=0,H01_frontmost=0,H02_frontmost=0)
  size=96;extent=cam.data.ortho_scale
  for i in range(size):
   for j in range(size):
    p=focus+right*((i+.5)/size-.5)*extent+up*((j+.5)/size-.5)*extent
    ha=A.ray_cast(p,direction,2.0);hb=B.ray_cast(p,direction,2.0);hs=body_tree.ray_cast(p,direction,2.0)
    da=ha[3]if ha[0]is not None else float('inf');db=hb[3]if hb[0]is not None else float('inf');ds=hs[3]if hs[0]is not None else float('inf')
    if math.isfinite(min(da,db)):count['union']+=1
    if math.isfinite(max(da,db)):count['projection_overlap']+=1
    if da<min(db,ds):count['H01_frontmost']+=1
    if db<min(da,ds):count['H02_frontmost']+=1
  projection[cam.name.rsplit('_',1)[-1]]=count
 root_visibility={}
 for name,(vs,ts,T,cap) in lock_geom.items():
  # Exact generated root cap center and its ring, not a proxy point.
  vis=[rays_hidden(q,[A,B,body_tree])for q in vs[:n]+[vs[cap]]]
  root_visibility[name]={cam.name.rsplit('_',1)[-1]:sum(row[j]for row in vis)
      for j,cam in enumerate(cams)}
 root_visibility['samples_per_lock']=n+1
 r.update(actual_root_samples_occluded_counts=root_visibility,pair_actual_contact_count=len(pairs),pair_hidden_all_four_count=hidden,pair_unknown_intersection_count=unknown,pair_outside_both_declared_root_intervals=outside_root,pair_visible_contact_count=visible,actual_projection=projection,root_contact_visibility_is_scoped_diagnostic=True)
 # Do not accept actual skin contact merely because it is root. Measure it
 # independently; any body root touch needs explicit later review, not hidden by plan.
 r['strict_two_volume_source_pass']=all(x['individual_strict_source_pass'] and x['actual_root_contact_pairs']==0 for x in r['locks'].values()) and not outside_root and not unknown and not visible
else:r['strict_two_volume_source_pass']=False
assert before==source_digest() and sha(source)==r['source_sha256']
p=out/'Fate-H01-H02-Primary02-TwoVolumes-DRAFT.blend';bpy.ops.wm.save_as_mainfile(filepath=str(p),compress=True)
r.update(blend_sha256=sha(p),source_unchanged=True);(out/'receipt.json').write_text(json.dumps(r,indent=2)+'\n')
print(json.dumps({k:v for k,v in r.items()if k!='locks'},indent=2))
print({k:{q:v for q,v in l.items()if q not in ('root_witness','artist_section_rows','review')}for k,l in r['locks'].items()})
