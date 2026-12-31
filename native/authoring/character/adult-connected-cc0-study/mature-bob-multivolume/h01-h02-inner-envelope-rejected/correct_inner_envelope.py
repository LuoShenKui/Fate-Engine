"""One targeted artist inner-envelope edit on exact rejected wire source.
No new root/center controls, no whole-shape shrink, no acceptance bypass.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
src,proof,module,out=map(Path,sys.argv[sys.argv.index('--')+1:]);out.mkdir(exist_ok=False)
sys.path.insert(0,str(module));import fate_hair_plate as hp;import fate_hair_volume_lock as hv
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
prior=json.loads(proof.read_text());assert sha(src)==prior['blend_sha256']=='18a6d91954bca0c88ee5af83fb272bd4370f7d9da5673bbbeb7724699ad3f537'
assert not prior['strict_two_volume_source_pass'] and all(not x['individual_strict_source_pass'] for x in prior['locks'].values())
bpy.ops.wm.open_mainfile(filepath=str(src),use_scripts=False);s=bpy.context.scene
body=s.objects['Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft'];scalp=s.objects['ExactPrimary02ScalpWitness']
hp.register();hv.register();s.fate_hair_scalp=scalp;s.fate_hair_root_tolerance=.007
def source_digest():
 return hp.digest(dict(name=body.name,matrix=hp.mat(body),materials=[m.name for m in body.data.materials],material_indices=[p.material_index for p in body.data.polygons],verts=[list(v.co)for v in body.data.vertices],faces=[list(p.vertices)for p in body.data.polygons],uv={u.name:[list(l.uv)for l in u.data]for u in body.data.uv_layers},mods=[(m.name,m.type,m.show_viewport,m.show_render,getattr(m,'levels',None),getattr(m,'render_levels',None))for m in body.modifiers]))
assert source_digest()==prior['source_skin_digest'] and hp.mesh_snapshot(scalp)[2]==prior['neutral_snapshot_sha256']
def evaluated(o):
 e=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=e.to_mesh();m.calc_loop_triangles();result=([e.matrix_world@v.co for v in m.vertices],[tuple(p.vertices)for p in m.loop_triangles]);e.to_mesh_clear();return result
v,t=evaluated(body);body_tree=BVHTree.FromPolygons(v,t,all_triangles=True)
sv=[scalp.matrix_world@v.co for v in scalp.data.vertices];st=[tuple(p.vertices)for p in scalp.data.polygons];tree=BVHTree.FromPolygons(sv,st,all_triangles=True)
# Actual measurements at H01 rows5/6/7 near the -width-axis side:
# minima -2.147/-2.746/-1.484mm; adjacent intervals4..7 cross.
# H02 row5 +depth-axis side min -.605mm; intervals4..5 cross.
# Author local inner-wall camber explicitly, preserving all outer-half
# vertices and the declared centerline stations. The actual ring centroid
# may shift a little; record it (do not push a safe inner side back inward).
# Millimetre peak displacement per named ring, not an optimizer or uniform shrink.
CORRECTIONS={
 'H01':{'axis':'width','side':-1,'signed_outward_mm':{4:3.,5:6.,6:7.,7:6.,8:2.}},
 'H02':{'axis':'depth','side':1,'signed_outward_mm':{4:1.2,5:3.2,6:1.5}}
}
n=16;previews={};lock_geom={};r=dict(prior_wire_sha256=sha(src),prior_receipt_sha256=sha(proof),source_skin_digest=prior['source_skin_digest'],source_scalp_sha256=prior['neutral_snapshot_sha256'],source_skin_still_rejected=True,canonical_tool_sha256=sha(module/'fate_hair_volume_lock.py'),locks={},art_accepted=False,runtime_accepted=False)
def local_sign(q):
 p,n,i,d=tree.find_nearest(q);return 1000*(q-p).dot(n)
for name,l in prior['locks'].items():
 guide=s.objects[name+'_EditableRootToTaper'];assert not s.objects.get(name+'_PrimaryVolume_Draft')
 old=[x.co.copy()for x in guide.data.vertices];old_world=[guide.matrix_world@x for x in old];assert len(old)==n*len(l['artist_section_rows'])
 spec=CORRECTIONS[name];changed=set();changes=[]
 M=guide.matrix_world;inverse=M.inverted()
 for i,peak in spec['signed_outward_mm'].items():
  ring=old_world[i*n:(i+1)*n];c=sum(ring,Vector())/n
  axis=(ring[0 if spec['axis']=='width' else 4]-c).normalized()
  # Axis sign precisely matches actual independently measured inward half;
  # displacement moves in that same plane away from scalp. Squared
  # directional camber smoothly vanishes at protected half-boundary.
  for j in range(n):
   w=(math.cos(math.tau*j/n)if spec['axis']=='width' else math.sin(math.tau*j/n))*spec['side']
   if w<=1e-10:continue
   delta=axis*(-spec['side']*peak*.001*w*w);idx=i*n+j
   guide.data.vertices[idx].co=inverse@(ring[j]+delta);changed.add(idx)
  new=[M@x.co for x in guide.data.vertices[i*n:(i+1)*n]];newc=sum(new,Vector())/n
  changes.append(dict(ring=i,authored_width_depth_and_center_unchanged=True,actual_centroid_shift_mm=(newc-c).length*1000,prior_min_local_signed_mm=min(local_sign(q)for q in ring),new_min_local_signed_mm=min(local_sign(q)for q in new),changed_ring_vertices=[j for j in range(n)if i*n+j in changed]))
 assert all(tuple(guide.data.vertices[i].co)==tuple(old[i]) for i in range(len(old)) if i not in changed)
 assert all(i>=n for i in changed) # Exact original root wire ring
 guide.data.update();bpy.context.view_layer.update()
 lr=dict(root_witness=l['root_witness'],authored_centerline_rows=l['artist_section_rows'],changed_indices=sorted(changed),explicit_inner_wall_camber=spec,actual_changes=changes,protected_outer_and_remaining_wire_exact=True)
 try:
  ob=hv.build_preview(s,guide,s.collection);ob.name=name+'_PrimaryVolume_Draft';guide.hide_set(True);bpy.context.view_layer.update()
  review=hv.review(s,ob);ov,ot=evaluated(ob);bt=BVHTree.FromPolygons(ov,ot,all_triangles=True);body_pairs=bt.overlap(body_tree)
  cap=len(ov)-2
  def root_interval(ids):return all(k<2*n or k==cap for k in ids)
  nonroot=[(i,j)for i,j in body_pairs if not root_interval(ot[i])]
  lr.update(review=review,actual_body_contact_pairs=len(body_pairs),actual_nonroot_contact_pairs=len(nonroot),actual_root_contact_pairs=len(body_pairs)-len(nonroot),preview=ob.name,individual_strict_source_pass=not nonroot)
  previews[name]=ob;lock_geom[name]=(ov,ot,bt,cap)
  for p in ob.data.polygons:p.use_smooth=True
 except ValueError as e:
  lr.update(individual_strict_source_pass=False,failure=str(e));print(name,'CLOSED TOOL REJECTED',e)
 r['locks'][name]=lr
# Pair/root review code is exact previous policy, not a redefinition.
def bary(p,a,b,c):
 u=b-a;w=c-a;q=p-a;uu=u.dot(u);uw=u.dot(w);ww=w.dot(w);qu=q.dot(u);qw=q.dot(w);den=uu*ww-uw*uw
 if abs(den)<1e-24:return None
 i=(qu*ww-qw*uw)/den;j=(qw*uu-qu*uw)/den;return (1-i-j,i,j)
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
assert source_digest()==prior['source_skin_digest'] and hp.mesh_snapshot(scalp)[2]==prior['neutral_snapshot_sha256'] and sha(src)==prior['blend_sha256']
p=out/'Fate-H01-H02-Primary02-InnerEnvelope-DRAFT.blend';bpy.ops.wm.save_as_mainfile(filepath=str(p),compress=True);r.update(blend_sha256=sha(p),source_unchanged=True)
(out/'receipt.json').write_text(json.dumps(r,indent=2)+'\n')
print(json.dumps({k:v for k,v in r.items()if k!='locks'},indent=2))
for k,l in r['locks'].items():print(k,json.dumps({q:v for q,v in l.items()if q not in ('root_witness','authored_centerline_rows','changed_indices','review')},indent=2))
