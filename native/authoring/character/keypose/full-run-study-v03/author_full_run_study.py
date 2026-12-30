"""Independent artist-authored running gait over Body-v03 original rest rig.
Offline 24Hz action, explicit contact trajectory and new visual root channels.
No legacy guard bypass, native signing, or approved-motion replacement.
"""
import bpy,sys,json,math,hashlib,importlib
from pathlib import Path
from collections import Counter
from mathutils import Vector,Quaternion,Matrix
from mathutils.bvhtree import BVHTree
args=sys.argv[sys.argv.index('--')+1:];base,v2,out=map(Path,args[:3]);review=len(args)==4 and args[3]=='--review';out.mkdir(parents=True,exist_ok=False)
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source_sha=sha(bpy.data.filepath);m=importlib.import_module('bl_ext.fate_local.fate_authoring').motion
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_body_v03'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];body=sc.objects['Fate_OriginalBody_Authoring_v03_UNAPPROVED'];source_action=rig.animation_data.action;rig.animation_data.action=None;restsig=m.rest_signature(rig)
old_doc,t,clock=m.baseline(base.read_bytes());v2_tracks={x['node']:x['rotation_xyzw']for x in json.loads(v2.read_text())['tracks']};restq={b.name:(b.parent.matrix_local.inverted()@b.matrix_local).to_quaternion().normalized()if b.parent else m.QID for b in rig.data.bones}
D=float(clock[-1]);SPEED=1.875;SUPPORT=.40;TRAVEL=SPEED*D;SWEEP=TRAVEL*SUPPORT;GROUND=.020
# Explicit artist timing landmarks. 12 selected key poses across a 17x24Hz
# cycle; additional samples support interpolation. Distinct flight at 7,15.
MARKERS={0:'L contact / R early recovery',1:'L impact compression',2:'L stance / R heel up',4:'L passing / R knee through',6:'L push-off / R lead',7:'flight into R contact',8:'R contact / L early recovery',9:'R impact compression',10:'R stance / L heel up',12:'R passing / L knee through',14:'R push-off / L lead',15:'flight into L contact',16:'loop'}
# Half-cycle visual root/drive. Ground-relative root Z offset (m), lateral
# shift (m) toward stance, pelvic tilt, shoulder forward lean, pelvic yaw.
# Contact compression then rise/apex; mirrored lateral/twist second half.
ROOT_KEYS=[(0.,-.040,.018,7.,10.,-4.),(.0625,-.058,.020,8.,12.,-3.),(.125,-.055,.018,8.,12.,-1.),(.25,-.038,.010,6.,11.,2.),(.375,-.027,.000,5.,10.,4.),(.40,-.020,.000,5.,10.,4.),(.4375,-.005,-.006,5.,10.,3.),(.50,-.040,-.018,7.,10.,4.)]
# Foot stance contact pivot heel→flat→toe. Pitch negative raises toe.
STANCE_PITCH=[(0.,-15.),(.18,-4.),(.35,0.),(.65,0.),(.86,14.),(1.,28.)]
# Swing keys from toe-off to next touchdown: explicit trailing foot high
# recovery, passing and lead reach. Values y (m relative moving root),
# sole clearance (m), pitch deg. Positive y is rear, -Y travel.
SWING=[(0.,SWEEP/2,0.,28.),(.10,.235,.105,40.),(.25,.180,.235,32.),(.43,.055,.235,12.),(.60,-.115,.185,-6.),(.78,-.245,.100,-20.),(.90,-.278,.047,-18.),(1.,-SWEEP/2,0.,-15.)]
# Intentional run arm cycle relative to each same-side leg phase: elbow backs
# when knee forward, leads when leg trails. Elbow bend and axial direction
# chosen so rear wrist approaches hip, front wrist approaches lower chest.
ARM=[(0.,.185,82.),(.125,.110,84.),(.25,-.025,96.),(.375,-.105,101.),(.50,-.095,99.),(.625,-.015,94.),(.75,.075,86.),(.875,.155,82.),(1.,.185,82.)]
# Piecewise interpolation: hand-authored poses are the design; smoothstep on
# curve values except support trajectory (linear) for exact planted progress.
def curve(rows,p,smooth=True):
 for a,b in zip(rows,rows[1:]):
  if p<=b[0]+1e-9:
   q=max(0.,min(1.,(p-a[0])/(b[0]-a[0])));q=q*q*(3-2*q)if smooth else q
   return tuple(x+(y-x)*q for x,y in zip(a[1:],b[1:]))
 return rows[-1][1:]
def reset():
 for b in rig.pose.bones:b.rotation_mode='QUATERNION';b.rotation_quaternion=m.QID;b.location=(0,0,0);b.scale=(1,1,1)
 bpy.context.view_layer.update()
def world_q(name,want):
 b=rig.pose.bones[name];cur=b.matrix.to_quaternion().normalized();b.rotation_quaternion=(b.rotation_quaternion@cur.inverted()@want).normalized();bpy.context.view_layer.update()
def world_y(name,direction):
 b=rig.pose.bones[name];cur=b.matrix.to_quaternion().normalized();want=((cur@Vector((0,1,0))).rotation_difference(direction.normalized())@cur).normalized();world_q(name,want)
def local_rot(name,axis,ang):
 b=rig.pose.bones[name];b.rotation_quaternion=(b.rotation_quaternion@Quaternion(axis,math.radians(ang))).normalized();bpy.context.view_layer.update()
def frame(direction,xref):
 y=Vector(direction).normalized();x=Vector(xref);x=(x-y*x.dot(y)).normalized();z=x.cross(y).normalized();return Matrix((x,y,z)).transposed().to_quaternion()
# Actual source rigid-foot reference vertices, not imagined shoe ground. The
# lowest posed foot vertex sets ankle elevation for chosen pivot pitch; no
# planted shoe clipping by construction on intentional 24Hz keys.
mesh=body.data;groups={g.index:g.name for g in body.vertex_groups};weights=[{groups[g.group]:float(g.weight)for g in v.groups if groups[g.group]in rig.data.bones}for v in mesh.vertices];footverts={}
for s in ('L','R'):
 n='Fate_Foot.'+s;footverts[s]=[i for i,w in enumerate(weights)if w.get(n,0)>.99];assert footverts[s]

def foot_target(side,p):
 rest=rig.data.bones['Fate_Foot.'+side].head_local;stance=p<=SUPPORT+1e-9
 if stance:
  q=min(1.,p/SUPPORT);py=-SWEEP/2+SWEEP*q;lift=0.;pitch=curve(STANCE_PITCH,q)[0]
 else:
  q=(p-SUPPORT)/(1-SUPPORT);py,lift,pitch=curve(SWING,q)
 rot=Quaternion((1,0,0),math.radians(pitch));rr=[(rot@(mesh.vertices[i].co-rest),mesh.vertices[i].co-rest,i)for i in footverts[side]]
 # Lowest actual foot vertex under pitch determines supporting pivot; choose
 # a central point among tied sole vertices to avoid lateral flicker.
 z0=min(v[0].z for v in rr);pivot=min((v for v in rr if v[0].z<=z0+1e-5),key=lambda v:abs(v[1].x))
 # Preserve pivot's horizontal footprint while rolling around heel/toe.
 y=py+pivot[1].y-pivot[0].y;z=GROUND+lift-z0
 return Vector((rest.x,y,z)),rot,{'phase':p,'support_intent':stance,'sole_clearance_goal_m':lift,'foot_pitch_deg':pitch,'footprint_relative_y_m':py,'pivot_source_vertex_id':pivot[2],'pivot_rest_relative_y_m':pivot[1].y}

def leg(side,p):
 n='Fate_Thigh.'+side;sn='Fate_Shin.'+side;fn='Fate_Foot.'+side;t=rig.pose.bones[n];s=rig.pose.bones[sn];f=rig.pose.bones[fn];h=t.head.copy();target,pitch,row=foot_target(side,p);l1=t.bone.length;l2=s.bone.length;d=target-h;L=d.length
 if L>=l1+l2-1e-4:raise ValueError(f'Unreachable ankle {side} p{p:.4f}: {L:.5f}>{l1+l2:.5f}; do not fake leg scale')
 along=(l1*l1-l2*l2+L*L)/(2*L);height=math.sqrt(max(0,l1*l1-along*along));axis=d.normalized();front=Vector((0,-1,0));bend=(front-axis*front.dot(axis)).normalized();k=h+axis*along+bend*height
 # Actual original bone rotation solved from source rest frame, no local
 # translation or scale of limb joints; world target must be reached.
 world_y(n,k-h);world_y(sn,target-s.head);rest=rig.data.bones[fn].matrix_local.to_quaternion().normalized();world_q(fn,(pitch@rest).normalized())
 row.update({'ankle_goal':list(target),'actual_ankle':list(f.head),'ankle_error_m':(f.head-target).length,'hip':list(h),'knee':list(s.head),'knee_bend_deg':math.degrees(math.acos(max(-1,min(1,(t.tail-t.head).normalized().dot((s.tail-s.head).normalized())))))})
 return row

def run_key(p):
 reset();half=p%0.5;sign=1 if p<.5 or p>=1 else -1;rz,sway,tilt,lean,twist=curve(ROOT_KEYS,half);sway*=sign;twist*=sign
 root=rig.pose.bones['Fate_Root'];root.matrix=Matrix.Translation(Vector((sway,0,rz)))@root.bone.matrix_local;bpy.context.view_layer.update()
 pel='Fate_Pelvis';q=rig.pose.bones[pel].matrix.to_quaternion().normalized();world_q(pel,(Quaternion((0,0,1),math.radians(twist))@Quaternion((1,0,0),math.radians(tilt))@q).normalized())
 l=leg('L',p%1);r=leg('R',(p+.5)%1)
 # Counter-rotate torso independently from pelvis, eye-line near horizontal.
 for n,pitch,yaw in [('Fate_Spine',lean, -twist*.20),('Fate_Chest',lean+3,-twist*1.1),('Fate_Head',2.,-twist*.1)]:
  neutral=rig.data.bones[n].matrix_local.to_quaternion().normalized();world_q(n,(Quaternion((0,0,1),math.radians(yaw))@Quaternion((1,0,0),math.radians(pitch))@neutral).normalized())
 for side,sgn,phase in [('L',1,p%1),('R',-1,(p+.5)%1)]:
  Y,bend=curve(ARM,phase);U=Vector((sgn*.145,Y,-.235)).normalized();aim=Vector((-sgn*.02,-1,.13));orth=(aim-U*aim.dot(U)).normalized();F=(U*math.cos(math.radians(bend))+orth*math.sin(math.radians(bend))).normalized()
  X=U.cross(F).normalized();X=X if X.x>0 else -X;u=f'Fate_UpperArm.{side}';fa=f'Fate_ForeArm.{side}';h=f'Fate_Hand.{side}';world_q(u,frame(U,Vector((1,0,0))));hinge=frame(F,X)
  tx=Vector((0,0,-sgn));x=hinge@Vector((1,0,0));want=(tx-F*tx.dot(F)).normalized();roll=math.atan2(F.dot(x.cross(want)),x.dot(want));world_q(fa,(Quaternion(F,roll*.25)@hinge).normalized())
  W=(F+Vector((-sgn*.04,0,-.055))).normalized();world_q(h,frame(W,tx))
  for digit,angles in [('Index',(27,36)),('Middle',(32,41)),('Ring',(36,43)),('Little',(34,39))]:
   for j,a in enumerate(angles,1):local_rot(f'Fate_{digit}{j}.{side}',(1,0,0),a)
  local_rot(f'Fate_Thumb1.{side}',(1,0,0),sgn*10);local_rot(f'Fate_Thumb2.{side}',(1,0,0),sgn*8)
 # Only visual root translation allowed in this offline study. All leg and
 # body joints remain pure rotations, original lengths and rest exact.
 assert all(b.location.length<1e-5 and all(abs(x-1)<1e-5 for x in b.scale)for b in rig.pose.bones if b.name!='Fate_Root')
 return {'phase':p,'logical_world_travel_y_m':float(-TRAVEL*p),'visual_root_z_m':rz,'visual_root_lateral_m':sway,'pelvis_tilt_deg':tilt,'L':l,'R':r,'flight_intent':not l['support_intent']and not r['support_intent']}
# Author actual 17 editable local rotation keys at native clock; root visual
# translation track intentionally new offline type. This is not native JSON.
records=[];poses=[]
for j in range(17):
 p=j/16;row=run_key(p);records.append(row);poses.append({'root_location':rig.pose.bones['Fate_Root'].location.copy(),'rotations':{b.name:b.rotation_quaternion.copy()for b in rig.pose.bones}})
# Loop must close exactly (root + all quaternions), logical progress separate.
assert (poses[0]['root_location']-poses[-1]['root_location']).length<1e-6 and all(m.qdist(poses[0]['rotations'][n],poses[-1]['rotations'][n])<.001 for n in poses[0]['rotations'])
# Actual 33 authored key and midpoint skin samples, no assumptions from
# signed V02/V03 pose study. For comparison, old/V2 maintain old visual root
# constant compensation -.08m and same underlying original body V03.
def posed(tag,j):
 i=j//2;alpha=(j%2)*.5;reset()
 if tag=='fullrun':
  for b in rig.pose.bones:
   a=poses[i]['rotations'][b.name];b.rotation_quaternion=a if not alpha else a.slerp(poses[i+1]['rotations'][b.name],alpha)
  a=poses[i]['root_location'];rig.pose.bones['Fate_Root'].location=a if not alpha else a.lerp(poses[i+1]['root_location'],alpha)
 else:
  tracks=t if tag=='original'else v2_tracks
  for b in rig.pose.bones:
   a=m.original_basis(b.name,i,tracks,restq);b.rotation_quaternion=a if not alpha else a.slerp(m.original_basis(b.name,i+1,tracks,restq),alpha)
  root=rig.pose.bones['Fate_Root'];root.matrix=Matrix.Translation(Vector((0,0,-.08)))@root.matrix
 bpy.context.view_layer.update()
mesh.calc_loop_triangles();tri=[tuple(q.vertices)for q in mesh.loop_triangles];rest=[v.co.copy()for v in mesh.vertices];normal=[];area=[];region=[]
for q in tri:
 a,b,c=q;u=(rest[b]-rest[a]).cross(rest[c]-rest[a]);area.append(u.length*.5);normal.append(u.normalized());ag=Counter()
 for i in q:ag.update(weights[i])
 region.append(ag.most_common(1)[0][0])
def audit(tag,j):
 posed(tag,j);dg=bpy.context.evaluated_depsgraph_get();e=body.evaluated_get(dg);em=e.to_mesh();p=[v.co.copy()for v in em.vertices];e.to_mesh_clear();tree=BVHTree.FromPolygons(p,tri,all_triangles=True,epsilon=0);pairs=sorted((a,b)for a,b in tree.overlap(tree)if a<b and not set(tri[a])&set(tri[b]));mat={b.name:(b.matrix@b.bone.matrix_local.inverted()).to_3x3()for b in rig.pose.bones};dots=[];armdots=[];rat=[];degen=0;bad=[]
 for fi,q in enumerate(tri):
  a,b,c=q;cross=(p[b]-p[a]).cross(p[c]-p[a]);A=cross.length*.5;degen+=A<1e-10
  if area[fi]>1e-10:rat.append(A/area[fi])
  exp=Vector()
  for i in q:
   for n,w in weights[i].items():exp+=(mat[n]@normal[fi])*w
  if cross.length>1e-9 and exp.length>1e-9:
   dot=cross.normalized().dot(exp.normalized());dots.append(dot)
   if dot<=0:bad.append({'triangle':fi,'dominant':region[fi],'dot':dot})
   if any(x in region[fi]for x in ('Arm','Hand','Thumb','Index','Middle','Ring','Little')):armdots.append(dot)
 garment={}
 for o in sc.objects:
  if o.type=='MESH'and ('Pleated_Skirt'in o.name or 'Tailored_Vest'in o.name):
   eg=o.evaluated_get(dg);gm=eg.to_mesh();gm.calc_loop_triangles();gp=[body.matrix_world.inverted()@o.matrix_world@v.co for v in gm.vertices];gt=[tuple(q.vertices)for q in gm.loop_triangles];eg.to_mesh_clear();garment[o.name]=len(set(tree.overlap(BVHTree.FromPolygons(gp,gt,all_triangles=True,epsilon=0))))
 feet={}
 for side in ('L','R'):
  v=min(footverts[side],key=lambda i:p[i].z);foot=p[v];ph=(j/32+(0 if side=='L'else .5))%1
  feet[side]={'lowest_sole_z_m':foot.z,'clearance_above_ground_m':foot.z-GROUND,'lowest_vertex_id':v,'contact_world_y_m':foot.y-TRAVEL*(j/32),'contact_vertex_y_m':foot.y,'support_intent':ph<=SUPPORT+1e-9,'arm_hand_head':list(rig.pose.bones['Fate_Hand.'+side].head),'elbow_head':list(rig.pose.bones['Fate_ForeArm.'+side].head),'knee_head':list(rig.pose.bones['Fate_Shin.'+side].head),'hip_head':list(rig.pose.bones['Fate_Thigh.'+side].head),'ankle_head':list(rig.pose.bones['Fate_Foot.'+side].head)}
 return {'sample_48hz_idx':j,'self_pairs':len(pairs),'self_pair_groups':dict(Counter('/'.join(sorted((region[a],region[b])))for a,b in pairs)),'degenerate':int(degen),'min_area_ratio':min(rat),'low_area':sum(x<.1 for x in rat),'all_min_orientation':min(dots),'all_inverse':len(bad),'inverse_faces':bad,'arm_min':min(armdots),'arm_inverse':sum(x<=0 for x in armdots),'garment_skin_BVH_pairs':garment,'feet':feet,'actual_flight':all(x['clearance_above_ground_m']>.008 for x in feet.values())}
results={tag:[audit(tag,j)for j in range(33)]for tag in ('original','v2','fullrun')}
new=results['fullrun'];skin_pass=all(x['self_pairs']==0 and x['degenerate']==0 and x['all_inverse']==0 and x['low_area']==0 for x in new);garment_pass=all(max(x['garment_skin_BVH_pairs'].values(),default=0)==0 for x in new)
plant=[x['clearance_above_ground_m']for row in new for x in row['feet'].values()if x['support_intent']];flight=[row['sample_48hz_idx']for row in new if row['actual_flight']];intended_flight=[row['sample_48hz_idx']for row in new if not any(x['support_intent']for x in row['feet'].values())]
# Evaluate stance contact at each 33 sample actual lowest foot vertex, compare
# world contact location for each same vertex during ground support run. The
# support pivot may move heel→toe, but any given pivot should not drift.
foot_drift={}
for side in ('L','R'):
 yy={}
 for row in new[:32]:
  v=row['feet'][side]
  if v['support_intent']:yy.setdefault(v['lowest_vertex_id'],[]).append(v['contact_world_y_m']+(TRAVEL if side=='R'and row['sample_48hz_idx']<16 else 0.))
 foot_drift[side]={str(i):max(q)-min(q)for i,q in yy.items()if len(q)>1}
receipt={'scope':'actual independent Body-v03 offline original full-run gait skin/garment diagnostic, no native/physical admission','source_private_body_sha256':source_sha,'old_move_sha256':sha(base),'old_v2_sha256':sha(v2),'rig_rest_signature':restsig,'original_native_clock_seconds':clock,'sample_48hz_count':33,'logical_speed_mps':SPEED,'logical_travel_per_cycle_m':TRAVEL,'stance_fraction':SUPPORT,'ground_plane_m':GROUND,'artist_key_intents':MARKERS,'key_records':records,'skin_pass':skin_pass,'skinned_garment_contact_pass':garment_pass,'stance_actual_clearance_minmax_m':[min(plant),max(plant)],'stance_pivot_world_drift_by_vertex_m':foot_drift,'intended_flight_samples':intended_flight,'actual_both_feet_clear_gt_8mm_samples':flight,'results':results,'native_admitted':False,'visual_accepted':False}
(out/'full-run-skin-contact-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n')
# Actual editable independent action with all authored rotations and visual
# root location keys, source 24Hz and marker poses. No motion candidate JSON
# under old guard schema; source-only recipe specifies new reviewed contract.
sc.render.fps=24;sc.frame_start=1;sc.frame_end=17;rig.animation_data.action=None
for j,q in enumerate(poses):
 sc.frame_set(j+1);reset()
 for b in rig.pose.bones:b.rotation_quaternion=q['rotations'][b.name];b.keyframe_insert(data_path='rotation_quaternion',frame=j+1)
 root=rig.pose.bones['Fate_Root'];root.location=q['root_location'];root.keyframe_insert(data_path='location',frame=j+1)
for f in rig.animation_data.action.fcurves:
 for k in f.keyframe_points:k.interpolation='LINEAR'
rig.animation_data.action.name='UNAPPROVED Full running gait 24Hz artist baseline';sc.timeline_markers.clear()
for k,label in MARKERS.items():sc.timeline_markers.new(label,frame=k+1)
sc.frame_set(1);sc.name='UNAPPROVED original Body-v03 full run gait study';sc['fate_offline_full_run']=True;sc['fate_offline_motion_native_admission']=False
bpy.data.libraries.write(str(out/'editable-offline-full-run.blend'),{sc},compress=True,fake_user=True)
recipe={'kind':'offline_new_original_run_motion_baseline_not_native_guard_compatible','source_body_v03_stream_sha_reference':'bd842531d00f0ffbf106df3e1f8f25d14754987a64f8765b8f14784597d8c35c','old_move_sha256':sha(base),'old_v2_sha256':sha(v2),'rig_rest_signature':restsig,'duration_seconds':D,'native_old_key_clock_seconds':clock,'logical_speed_mps':SPEED,'logical_horizontal_root_y_external':True,'logical_travel_m':TRAVEL,'support_fraction_per_leg':SUPPORT,'new_visual_root_translation_keys_xyz_local':[list(q['root_location'])for q in poses],'new_authored_rotation_keys_xyzw_local':{n:[m.xyzw(q['rotations'][n])for q in poses]for n in poses[0]['rotations']},'artist_intent_keys':MARKERS,'authored_parameter_tables':{'root':ROOT_KEYS,'stance_pitch':STANCE_PITCH,'swing':SWING,'arm':ARM},'contact_semantics':'heel/flat/toe footprint roll with exact source foot-pivot, independent visual root vertical/lateral channel, external logical -Y displacement, alternating .4 support and explicit flight intervals; no legacy guard signing','unsupported_native_channels':['Fate_Root location','Fate_Pelvis rotation','Fate_Hand.L/R and Thumb2.L/R','new protected Thigh/Shin/Foot rotation baseline'],'native_admitted':False,'visual_accepted':False}
(out/'source-only-full-run-recipe.json').write_text(json.dumps(recipe,indent=2)+'\n')
assert sha(bpy.data.filepath)==source_sha and m.rest_signature(rig)==restsig
print('DONE skin',skin_pass,'garment',garment_pass,'plant',min(plant),max(plant),'flight',flight,'intent',intended_flight,'recipe',sha(out/'source-only-full-run-recipe.json'))
