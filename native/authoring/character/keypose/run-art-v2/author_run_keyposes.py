"""Deliberate 8 authored run silhouettes plus loop, original Fate Motion tools.
Directions are hand-selected artist intent in original Blender world axes;
- Y is forward, Z up. Original legs/root unchanged. Source not modified.
"""
import bpy,importlib,json,hashlib,math,sys
from pathlib import Path
from mathutils import Vector,Quaternion,Matrix
args=sys.argv[sys.argv.index('--')+1:]
if len(args) not in (3,4) or (len(args)==4 and args[3]!='--replay-only'):raise ValueError('Usage: blender -b ORIGINAL.blend --python author_run_keyposes.py -- ORIGINAL.glb BASELINE.motion.json FRESH_OUTPUT [--replay-only]')
glb,baseline,out=map(Path,args[:3]);render_review=len(args)==3
out.mkdir(parents=True,exist_ok=False)
m=importlib.import_module('bl_ext.fate_local.fate_authoring').motion
source=bpy.context.scene;orig=source.objects['Fate_HeadRig_v01'];source_sha=hashlib.sha256(Path(bpy.data.filepath).read_bytes()).hexdigest();base_sha=hashlib.sha256(baseline.read_bytes()).hexdigest();bpy.context.view_layer.objects.active=orig;orig.select_set(True)
source.fate_keypose.original_glb=str(glb.resolve());source.fate_keypose.baseline_path=str(baseline.resolve());assert bpy.ops.fate_keypose.create()=={'FINISHED'}
sc=bpy.context.scene;rig,d,t,c,r=m.state(sc)
# Contact 1/5, passing 2/6, recovery 3/7, toe-off 4/8 are the
# existing protected leg samples. Paired left/right arc is consciously
# phase-mirrored rather than a constant extra elbow rotation.
# upper-arm forward/back signed Y, forearm rise Z; both arms assigned side table.
keys=[
 {'name':'L reach / R recovery','left':(+.145,-.18,-.035),'right':(-.145,-.21,+.12),'twist':-5,'lean':7},
 {'name':'L planted / R passing','left':(+.085,-.21,+.015),'right':(-.085,-.21,+.11),'twist':-3,'lean':8},
 {'name':'L release / R knee forward','left':(-.045,-.22,+.09),'right':(+.045,-.23,+.025),'twist':+2,'lean':9},
 {'name':'L trailing / R reach','left':(-.130,-.20,+.13),'right':(+.130,-.19,-.025),'twist':+5,'lean':8},
 {'name':'R reach / L recovery','left':(-.145,-.21,+.12),'right':(+.145,-.18,-.035),'twist':+5,'lean':7},
 {'name':'R planted / L passing','left':(-.085,-.21,+.11),'right':(+.085,-.21,+.015),'twist':+3,'lean':8},
 {'name':'R release / L knee forward','left':(+.045,-.23,+.025),'right':(-.045,-.22,+.09),'twist':-2,'lean':9},
 {'name':'R trailing / L reach','left':(+.130,-.19,-.025),'right':(-.130,-.20,+.13),'twist':-5,'lean':8}]
# Joint world orientations, solved from explicit silhouette directions; this is
# not a stored replacement rig. X is lateral; Y follows the long bone.
def frame(direction):
 y=Vector(direction).normalized();x=Vector((1,0,0));x=(x-y*x.dot(y)).normalized();z=x.cross(y).normalized()
 return Matrix((x,y,z)).transposed().to_quaternion()
bounded=[]
def set_world(name,want,cap=False):
 b=rig.pose.bones[name];cur=b.matrix.to_quaternion().normalized();delta=(cur.inverted()@want).normalized();q=(b.rotation_quaternion@delta).normalized()
 if cap:
  start=m.original_basis(name,(sc.frame_current-1)*2,t,r);req=m.qdist(start,q)
  if req>math.radians(85):
   bounded.append({'exposure':sc.frame_current,'bone':name,'requested_deg':math.degrees(req),'bounded_deg':85});q=start.slerp(q,math.radians(85)/req).normalized()
 b.rotation_quaternion=q;bpy.context.view_layer.update()
def local_rotate(name,axis,angle):
 b=rig.pose.bones[name];b.rotation_quaternion=(b.rotation_quaternion@Quaternion(axis,math.radians(angle))).normalized();bpy.context.view_layer.update()
def commit(names):
 m.set_selected(bpy.context,rig,[rig.pose.bones[n] for n in names]);assert bpy.ops.fate_keypose.commit_selected()=={'FINISHED'}
# Preview actual baseline and authored front/profile silhouettes at exact same
# camera/pose. Review all eight distinct exposure samples, not frame-picked.
sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=360;sc.render.resolution_y=360;sc.render.resolution_percentage=100;sh=sc.display.shading;sh.light='STUDIO';sh.color_type='SINGLE';sh.single_color=(.62,.60,.58);sh.show_cavity=True;sh.show_shadows=True
review=out/'review';review.mkdir();baseline_records=[];authored_records=[]
def snap(tag,k):
 row={'landmarks':m.pose_landmarks(rig),'bones':{},'images':{}}
 for s in ('L','R'):
  for p in ('Thigh','Shin','Foot','UpperArm','ForeArm','Hand','Index1','Index2','Middle1','Middle2','Ring1','Ring2','Little1','Little2','Thumb1'):
   n=f'Fate_{p}.{s}';b=rig.pose.bones[n];row['bones'][n]={'head':list(b.head),'tail':list(b.tail)}
 for view in (('front','profile') if render_review else ()):
  sc.camera=sc.objects[sc['fate_keypose_cam_'+view]];p=review/f'{tag}-{k:02d}-{view}.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);row['images'][view]=hashlib.sha256(p.read_bytes()).hexdigest()
 return row
for k in range(1,9):
 sc.frame_set(k);bpy.context.view_layer.update();baseline_records.append(snap('baseline',k))
for k,row in enumerate(keys,1):
 sc.frame_set(k);bpy.context.view_layer.update();changed=[]
 # Torso projects forward; counter-rotated shoulders across gait phase, gaze
 # toward travel direction without editing unsupported neck joint.
 neutral=rig.pose.bones['Fate_Spine'].matrix.to_quaternion().normalized()
 set_world('Fate_Spine',(Quaternion((0,0,1),math.radians(row['twist']*.35))@Quaternion((1,0,0),math.radians(row['lean']))@neutral).normalized());changed.append('Fate_Spine')
 set_world('Fate_Chest',(Quaternion((0,0,1),math.radians(row['twist']))@Quaternion((1,0,0),math.radians(row['lean']+3))@neutral).normalized());changed.append('Fate_Chest')
 set_world('Fate_Head',(Quaternion((0,0,1),math.radians(row['twist']*.1))@Quaternion((1,0,0),math.radians(2))@neutral).normalized());changed.append('Fate_Head')
 for side,sgn,name in [('L',1,'left'),('R',-1,'right')]:
  y,fy,fz=row[name];u=f'Fate_UpperArm.{side}';f=f'Fate_ForeArm.{side}'
  # reduced abduction and clearer opposite swing; elbow stays outside torso
  set_world(u,frame((sgn*.085,y,-.245)),cap=True)
  # Preserve inherited forearm roll; target actual anatomical swing axis by
  # shortest world rotation. Clamp the requested artistic change to 85 degrees
  # from original local key; never relax the current 90-degree authoring guard.
  b=rig.pose.bones[f];cur=b.matrix.to_quaternion().normalized();want=((cur@Vector((0,1,0))).rotation_difference(Vector((sgn*.020,fy,fz)).normalized())@cur).normalized();set_world(f,want,cap=True);changed.extend((u,f))
  # Relax fingers: moderate layered bend, not clenched hand or unsupported wrist.
  for digit,angles in [('Index',(15,22)),('Middle',(18,27)),('Ring',(22,30)),('Little',(24,33))]:
   for j,a in enumerate(angles,1):
    n=f'Fate_{digit}{j}.{side}';local_rotate(n,(1,0,0),a);changed.append(n)
  n=f'Fate_Thumb1.{side}';local_rotate(n,(1,0,0),8);changed.append(n)
 commit(changed)
 for n in changed:
  b=rig.pose.bones[n];delta=m.original_basis(n,(k-1)*2,t,r).inverted()@b.rotation_quaternion
  if m.qdist(delta,m.QID)>math.radians(90):raise ValueError(f'{k}: {n} exceeds native artist bound {math.degrees(m.qdist(delta,m.QID))}')
 authored_records.append(snap('authored',k))
assert bpy.ops.fate_keypose.copy_loop()=={'FINISHED'}
sc.frame_set(1);doc,changed,clock=m.candidate(sc)
sc.fate_keypose.output_dir=str(out/'motion-draft');assert bpy.ops.fate_keypose.export_unsigned_motion()=={'FINISHED'}
assert hashlib.sha256(Path(bpy.data.filepath).read_bytes()).hexdigest()==source_sha and hashlib.sha256(baseline.read_bytes()).hexdigest()==base_sha
# Explicit authored local deltas retained for reproducibility (no private source data).
*_,offsets=m.capture_delta(sc)
recipe={'scope':'authored rotation delta only; no original source model/motion or image','baseline_sha256':base_sha,'rig_glb_sha256':hashlib.sha256(glb.read_bytes()).hexdigest(),'clock_hz':24,'exposure_hz':12,'artist_pose_intent':keys,'bounded_requests':bounded,'modified_local_xyzw':{n:[m.xyzw(q) for q in offsets[n]] for n in sorted(changed)},'candidate_sha256':hashlib.sha256((out/'motion-draft/candidate.motion.json').read_bytes()).hexdigest(),'visual_accepted':False}
(out/'artist-keypose-recipe.json').write_text(json.dumps(recipe,indent=2)+'\n');(out/'silhouette-receipt.json').write_text(json.dumps({'baseline':baseline_records,'authored':authored_records,'scope':'actual neutral original B05 skin, no physical cloth or native visual acceptance','render_review_performed':render_review},indent=2)+'\n')
print('PASS deliberate run artist candidate',recipe['candidate_sha256'])
