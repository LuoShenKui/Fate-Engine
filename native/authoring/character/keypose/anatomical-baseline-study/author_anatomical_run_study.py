"""OFFLINE alternative anatomical run baseline study only. Independent rig
copy; no current native guard change, no signing and no runtime admission.
"""
import bpy,importlib,json,math,sys,hashlib,numpy as np
from collections import Counter
from pathlib import Path
from mathutils import Matrix,Vector,Quaternion
from mathutils.bvhtree import BVHTree
args=sys.argv[sys.argv.index('--')+1:]
if len(args) not in (4,5):raise ValueError('ORIGINAL.glb BASELINE.motion.json V2.motion.json NEW_OUTPUT [--review]')
glb,baseline,v2,out=map(Path,args[:4]);render_review=len(args)==5 and args[4]=='--review';out.mkdir(parents=True,exist_ok=False)
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest()
m=importlib.import_module('bl_ext.fate_local.fate_authoring').motion
source=bpy.context.scene;source_sha=sha(bpy.data.filepath);base_sha=sha(baseline);v2_sha=sha(v2);orig=source.objects['Fate_HeadRig_v01'];bpy.context.view_layer.objects.active=orig;orig.select_set(True)
source.fate_keypose.original_glb=str(glb.resolve());source.fate_keypose.baseline_path=str(baseline.resolve());assert bpy.ops.fate_keypose.create()=={'FINISHED'}
sc=bpy.context.scene;rig,d,t,c,r=m.state(sc);rest_sig=m.rest_signature(rig)
# This is a separate offline art admission experiment, not 90deg operator
# bypass or rewrite of old approved baseline. Existing exporter is disabled
# on this scene before saving. Root/legs are invariant at all native keys.
EXTRA={f'Fate_{n}.{s}' for s in ('L','R') for n in ('Hand','Thumb2')};EDIT=set(m.ALLOWED)|EXTRA
oldv2={x['node']:x['rotation_xyzw'] for x in json.loads(v2.read_text())['tracks']}
keys=[(.145,-.18,-.035,-.145,-.21,.12,-5,7),(.085,-.21,.015,-.085,-.21,.11,-3,8),(-.045,-.22,.09,.045,-.23,.025,2,9),(-.130,-.20,.13,.130,-.19,-.025,5,8),(-.145,-.21,.12,.145,-.18,-.035,5,7),(-.085,-.21,.11,.085,-.21,.015,3,8),(.045,-.23,.025,-.045,-.22,.09,-2,9),(.130,-.19,-.025,-.130,-.20,.13,-5,8)]
# For explicit orientation, long axis local Y; local X is hand width / thumb
# side, local +Z is inward palm plane. Inherited baseline wrist is identity
# in local rest; here explicit corrected hand palm-up input is an offline-only
# rotation, with roll distributed between forearm and hand.
def frame(direction,xref):
 y=Vector(direction).normalized();x=Vector(xref);x=(x-y*x.dot(y)).normalized();z=x.cross(y).normalized();return Matrix((x,y,z)).transposed().to_quaternion()
def set_world(name,want):
 b=rig.pose.bones[name];cur=b.matrix.to_quaternion().normalized();b.rotation_quaternion=(b.rotation_quaternion@cur.inverted()@want).normalized();bpy.context.view_layer.update()
def local_rotate(name,axis,ang):
 b=rig.pose.bones[name];b.rotation_quaternion=(b.rotation_quaternion@Quaternion(axis,math.radians(ang))).normalized();bpy.context.view_layer.update()
def posed_rows(tracks,index):
 for b in rig.pose.bones:
  b.rotation_mode='QUATERNION';b.rotation_quaternion=m.original_basis(b.name,index,tracks,r);b.location=(0,0,0);b.scale=(1,1,1)
 bpy.context.view_layer.update()
# Store only independently authored delta from old original at 12 exposures.
rig.animation_data.action=None;offsets={n:[] for n in sorted(EDIT)};diagnostics=[]
for k,key in enumerate(keys):
 posed_rows(t,k*2);ly,lfy,lfz,ry,rfy,rfz,twist,lean=key
 neutral=rig.pose.bones['Fate_Spine'].matrix.to_quaternion().normalized()
 for n,weight,pitch in [('Fate_Spine',.35,lean),('Fate_Chest',1.,lean+3),('Fate_Head',.1,2)]:set_world(n,(Quaternion((0,0,1),math.radians(twist*weight))@Quaternion((1,0,0),math.radians(pitch))@neutral).normalized())
 row={}
 for side,sgn,y,fy,fz in [('L',1,ly,lfy,lfz),('R',-1,ry,rfy,rfz)]:
  u=f'Fate_UpperArm.{side}';f=f'Fate_ForeArm.{side}';h=f'Fate_Hand.{side}'
  # Preserve a compact arm corridor outside the ribcage. Shoulder intentionally
  # narrowed but sufficient clearance is tested by real skin BVH below.
  # Compact body-side upper arc: front elbow under shoulder, rear
  # elbow slightly behind; target tight 96–100deg anatomical flex.
  U=Vector((sgn*.155,y*.50,-.245)).normalized();aim=Vector((-sgn*.012,-1,.20));orth=(aim-U*aim.dot(U)).normalized();bend=math.radians(98+2*(1 if y<0 else -1));F=(U*math.cos(bend)+orth*math.sin(bend)).normalized();
  X=U.cross(F).normalized();X=X if X.x>0 else -X
  set_world(u,frame(U,Vector((1,0,0))));hinge=frame(F,X)
  # Roll along forearm long axis to orient thumb toward roof of hand; distribute
  # 25% roll across forearm and remainder in wrist. No additional twist bone.
  target=Vector((0,0,-sgn));current_x=hinge@Vector((1,0,0));want_x=(target-F*target.dot(F)).normalized();roll=math.atan2(F.dot(current_x.cross(want_x)),current_x.dot(want_x));fore=(Quaternion(F,roll*.25)@hinge).normalized();set_world(f,fore)
  # Wrist still extends along forearm, slightly inward and relaxed; roll only
  # remainder. Explicit hand width axis sends thumb up and palm toward torso.
  W=(F+Vector((-sgn*.04,0,-.07))).normalized();set_world(h,frame(W,target))
  # moderate two-segment curl toward actual inward palm (+Z local). Different
  # digit angles soften silhouette rather than flat synchronized finger rake.
  for digit,angles in [('Index',(18,26)),('Middle',(22,30)),('Ring',(25,33)),('Little',(24,31))]:
   for j,a in enumerate(angles,1):local_rotate(f'Fate_{digit}{j}.{side}',(1,0,0),a)
  local_rotate(f'Fate_Thumb1.{side}',(1,0,0),sgn*8);local_rotate(f'Fate_Thumb2.{side}',(1,0,0),sgn*6)
  row[side]={'hinge_to_thumb_roll_deg':math.degrees(roll),'forearm_roll_share_deg':math.degrees(roll*.25),'old_elbow_delta_deg':math.degrees(m.qdist(m.original_basis(f,k*2,t,r),rig.pose.bones[f].rotation_quaternion)),'old_wrist_delta_deg':math.degrees(m.qdist(m.original_basis(h,k*2,t,r),rig.pose.bones[h].rotation_quaternion))}
 diagnostics.append(row)
 for n in offsets:
  qq=(m.original_basis(n,k*2,t,r).inverted()@rig.pose.bones[n].rotation_quaternion).normalized()
  if offsets[n] and qq.dot(offsets[n][-1])<0:qq.negate()
  offsets[n].append(qq)
for n in offsets:offsets[n].append(offsets[n][0].copy())
# Distinct offline study rotations sampled on exact old native clock; format
# never submitted to old original guard or native stage. Preserve source rows
# for leg tracks by reference, do not recompute them.
new={n:a for n,a in t.items() if n not in EDIT}
for n,a in offsets.items():
 rr=[];prev=None
 for j,k in enumerate(c):
  delta=a[j//2] if j%2==0 else a[j//2].slerp(a[j//2+1],.5)
  b=m.quat(t[n][j][1:]) if n in t else r[n];q=(b@delta).normalized()
  if prev and q.dot(prev)<0:q.negate()
  rr.append([k,*m.xyzw(q)]);prev=q
 new[n]=rr
assert all(new[n]==t[n] for n in m.PROTECTED)
assert m.rest_signature(rig)==rest_sig
# Actual evaluated original mesh B05; compare topology, skin degeneracy and
# nonadjacent self-BVH overlaps each native row. Body mesh region based on
# source weights, excluding nondeform SEM groups from classification.
body=next(o for o in sc.objects if o.name.startswith('Fate_BaseBody_v01_KeyposeDraft'));mesh=body.data;mesh.calc_loop_triangles();tris=[tuple(x.vertices) for x in mesh.loop_triangles];verts=[v.co.copy() for v in mesh.vertices]
weights=[];groups={g.index:g.name for g in body.vertex_groups}
for v in mesh.vertices:
 ws={groups[x.group]:float(x.weight) for x in v.groups if groups[x.group] in rig.data.bones};weights.append(ws)
assert all(abs(sum(w.values())-1)<1e-4 for w in weights)
def region(t):
 agg=Counter();
 for i in t:
  for n,v in weights[i].items():agg[n]+=v
 n=agg.most_common(1)[0][0]
 if any(x in n for x in ('Hand','Thumb','Index','Middle','Ring','Little')):return 'hand'+n[-2:]
 if any(x in n for x in ('UpperArm','ForeArm')):return 'arm'+n[-2:]
 return 'body'
regions=list(map(region,tris));
def joint_region(tri):
 agg=Counter()
 for vi in tri:
  for n,w in weights[vi].items():agg[n]+=w
 n=agg.most_common(1)[0][0]
 c0=sum((verts[i] for i in tri),Vector())/3
 if 'Arm' in n:
  side=n[-2:];joints=[('shoulder',rig.data.bones['Fate_UpperArm'+side].head_local),('elbow',rig.data.bones['Fate_ForeArm'+side].head_local),('wrist',rig.data.bones['Fate_Hand'+side].head_local)]
  name,point=min(joints,key=lambda q:(c0-q[1]).length)
  if (c0-point).length<.09:return name+side
  return 'armshaft'+side
 return n
joint_regions=list(map(joint_region,tris));area=lambda p,t:((p[t[1]]-p[t[0]]).cross(p[t[2]]-p[t[0]])).length*.5
restarea=[area(verts,t) for t in tris];restnorm=[]
for a,b,c0 in tris:restnorm.append((verts[b]-verts[a]).cross(verts[c0]-verts[a]).normalized())
# Per triangle expected normal transports the source normal using weighted
# bone linear rotation matrices. This is a local skin orientation diagnostic.
def mesh_report(index,tag,tracks):
 posed_rows(tracks,index);deps=bpy.context.evaluated_depsgraph_get();ob=body.evaluated_get(deps);ev=ob.to_mesh();p=[v.co.copy() for v in ev.vertices];assert len(p)==len(verts);ob.to_mesh_clear()
 tree=BVHTree.FromPolygons(p,tris,all_triangles=True,epsilon=0);pairs={(a,b) for a,b in tree.overlap(tree) if a<b and not set(tris[a])&set(tris[b])};reg=Counter('/'.join(sorted((regions[a],regions[b]))) for a,b in pairs)
 ar=[area(p,t) for t in tris];rat=[a/b for a,b in zip(ar,restarea) if b>1e-10]
 normaldot=[];armdot=[];matrices={n:(b.matrix@b.bone.matrix_local.inverted()).to_3x3() for n,b in ((b.name,b) for b in rig.pose.bones)}
 for i,tri in enumerate(tris):
  aa,bb,cc=tri;cur=(p[bb]-p[aa]).cross(p[cc]-p[aa]);
  if cur.length<1e-9:continue
  exp=Vector();
  for v in tri:
   for n,w in weights[v].items():exp+=(matrices[n]@restnorm[i])*w
  if exp.length<1e-9:continue
  dot=cur.normalized().dot(exp.normalized());normaldot.append(dot)
  if regions[i]!='body':armdot.append(dot)
 # Compare arm and hand triangle contacts against vest and skirt skin meshes.
 armindices=[i for i,g in enumerate(regions) if g!='body'];atris=[tris[i] for i in armindices];armtree=BVHTree.FromPolygons(p,atris,all_triangles=True,epsilon=0)
 garment={}
 for o in sc.objects:
  if o.type=='MESH' and ('Pleated_Skirt' in o.name or 'Tailored_Vest' in o.name):
   e=o.evaluated_get(deps);em=e.to_mesh();em.calc_loop_triangles();vp=[body.matrix_world.inverted()@o.matrix_world@v.co for v in em.vertices];tt=[tuple(t.vertices) for t in em.loop_triangles];e.to_mesh_clear();gt=BVHTree.FromPolygons(vp,tt,all_triangles=True,epsilon=0);pp=set(armtree.overlap(gt));garment[o.name]={'pair_count':len(pp),'hand_pairs':sum(regions[armindices[a]].startswith('hand') for a,b in pp)}
 foot={f'Fate_Foot.{s}':list(rig.pose.bones[f'Fate_Foot.{s}'].head) for s in ('L','R')}
 wrist={}
 for s in ('L','R'):
  b=rig.pose.bones[f'Fate_Hand.{s}'];w=b.matrix.to_quaternion();n=rig.pose.bones[f'Fate_ForeArm.{s}'];F=(n.tail-n.head).normalized();W=(b.tail-b.head).normalized();wrist[s]={'elbow_bend_deg':math.degrees(math.acos(max(-1,min(1,(rig.pose.bones[f'Fate_UpperArm.{s}'].tail-rig.pose.bones[f'Fate_UpperArm.{s}'].head).normalized().dot(F))))),'hand_fore_aft_relative_chest_m':float(b.head.y-rig.pose.bones['Fate_Chest'].head.y),'wrist_axis_bend_deg':math.degrees(math.acos(max(-1,min(1,F.dot(W))))),'palm_inward_dot':(w@Vector((0,0,1))).dot(Vector((-1 if s=='L' else 1,0,0))),'thumbup_dot':((w@Vector((-1 if s=='L' else 1,0,0))).dot(Vector((0,0,1))))}
 return {'native_index':index,'zero_area':sum(a<1e-10 for a in ar),'area_ratio_min':min(rat),'area_ratio_below_0.1':sum(x<.1 for x in rat),'area_ratio_max':max(rat),'normal_orientation_min':min(normaldot),'normal_orientation_nonpositive':sum(x<=0 for x in normaldot),'arm_hand_normal_min':min(armdot),'arm_hand_nonpositive':sum(x<=0 for x in armdot),'body_self_pairs':len(pairs),'self_regions':dict(reg),'self_anatomic_regions':dict(Counter('/'.join(sorted((joint_regions[a],joint_regions[b]))) for a,b in pairs)),'skin_garment_pairs':garment,'foot_head':foot,'wrist':wrist},pairs
results={tag:[] for tag in ('baseline','v2','offline')};allpairs={tag:[] for tag in results}
for j in range(len(c)):
 for tag,tracks in [('baseline',t),('v2',oldv2),('offline',new)]:
  rec,pairs=mesh_report(j,tag,tracks);results[tag].append(rec);allpairs[tag].append(pairs)
 assert results['offline'][-1]['foot_head']==results['baseline'][-1]['foot_head']==results['v2'][-1]['foot_head']
for j in range(len(c)):
 for tag in ('v2','offline'):
  newp=allpairs[tag][j]-allpairs['baseline'][j];results[tag][j]['new_self_pair_count']=len(newp);results[tag][j]['new_self_regions']=dict(Counter('/'.join(sorted((regions[a],regions[b]))) for a,b in newp))
receipt={'scope':'OFFLINE native clock B05 body actual evaluated Blender skin/BVH; no native physics, not production admission','original_glb_sha256':sha(glb),'original_baseline_motion_sha256':base_sha,'v2_sha256':v2_sha,'original_blend_sha256':source_sha,'rest_signature':rest_sig,'triangle_count':len(tris),'vertex_count':len(verts),'protected_foot_positions_exact_every_native_key':True,'native_clock_exact':True,'rows':results,'new_joint_orientation_diagnostics':diagnostics,'render_review':render_review,'visual_accepted':False,'native_signed':False}
(out/'skin-contact-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
# Compare all distinct 12fps exposure images, with same source camera, no new
# skin or stylized art. Private images only. Extra wrist views use common
# full-body cameras; production review still separate.
if render_review:
 review=out/'review';review.mkdir();sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=420;sc.render.resolution_y=420;sc.render.resolution_percentage=100;sh=sc.display.shading;sh.light='STUDIO';sh.color_type='SINGLE';sh.single_color=(.62,.60,.58);sh.show_cavity=True;sh.show_shadows=True
 for tag,tracks in [('baseline',t),('v2',oldv2),('offline',new)]:
  for k in range(8):
   posed_rows(tracks,k*2)
   for view in ('front','profile'):
    sc.camera=sc.objects[sc['fate_keypose_cam_'+view]];path=review/f'{tag}-{k+1:02d}-{view}.png';sc.render.filepath=str(path);bpy.ops.render.render(write_still=True)
# Save independent editable offline alternative reference action at exact 24Hz.
# Disable current Fate authoring scene marker (unsupported wrist tracks) so
# existing exporter rejects instead of accidentally publishing this study.
sc.render.fps=24;sc.frame_start=1;sc.frame_end=len(c)
for j in range(len(c)):
 sc.frame_set(j+1);posed_rows(new,j)
 for n in new:rig.pose.bones[n].keyframe_insert(data_path='rotation_quaternion',frame=j+1)
rig.animation_data.action.name='UNAPPROVED Anatomical Run Baseline Study 24Hz';sc.frame_set(1)
for k in list(sc.keys()):
 if k.startswith('fate_keypose_') and k not in ('fate_keypose_rig','fate_keypose_rest_sha'):del sc[k]
sc.name='UNAPPROVED offline anatomical run baseline';sc['fate_offline_motion_study']=True;sc['fate_offline_motion_native_admission']=False
bpy.data.libraries.write(str(out/'offline-editable-study.blend'),{sc},fake_user=True,compress=True)
recipe={'kind':'offline_art_baseline_study_only','source_baseline_sha256':base_sha,'source_glb_sha256':sha(glb),'source_v2_sha256':v2_sha,'rest_signature':rest_sig,'native_clock_hz':24,'native_key_count':len(c),'duration_seconds':d['duration_seconds'],'artist_exposure_hz':12,'artist_intent_rows':keys,'new_local_offset_xyzw':{n:[m.xyzw(q) for q in z] for n,z in offsets.items()},'protected_tracks_unchanged':True,'extra_offline_only_bones':sorted(EXTRA),'no_native_signing':True,'native_admitted':False,'visual_accepted':False}
(out/'offline-authored-delta-recipe.json').write_text(json.dumps(recipe,indent=2)+'\n');assert sha(bpy.data.filepath)==source_sha and sha(baseline)==base_sha and sha(v2)==v2_sha
print('PASS offline study data and comparison, NOT art/physical acceptance',sha(out/'offline-authored-delta-recipe.json'))
