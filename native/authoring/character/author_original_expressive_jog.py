"""First original Fate locomotion authoring candidate: analytical two-link leg
IK with explicit world-space foot trajectories, independent of external motion.
A vertical visual-root compensation is exported as metadata; game integration
and contact/physical validation are required before calling it a run.
"""
import bpy,sys,json,math
from pathlib import Path
from mathutils import Vector,Matrix
args=sys.argv[sys.argv.index('--')+1:];src,out=args[:2];stride_arg,arm_spread,arm_swing,elbow,lean,twist=map(float,args[2:]);assert .40<=stride_arg<=.55 and .30<=arm_spread<=.60 and .20<=arm_swing<=.50 and 35<=elbow<=75 and 3<=lean<=8 and 2<=twist<=8;out=Path(out);out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=src)
rig=bpy.data.objects['Fate_HeadRig_v01'];scene=bpy.context.scene
scene.render.fps=24;scene.frame_start=1;scene.frame_end=17
duration=16/24;support=.40;stride=stride_arg;speed=stride/(duration*support);root_offset=-.080
def smooth(t):return t*t*(3-2*t)
def frame_matrix(bone,point,direction):
 rest=bone.matrix_local.to_quaternion();axis=rest@Vector((0,1,0));q=axis.rotation_difference(direction.normalized())@rest
 return Matrix.Translation(point)@q.to_matrix().to_4x4()
def leg(side,phase):
 t=rig.pose.bones['Fate_Thigh.'+side];s=rig.pose.bones['Fate_Shin.'+side];f=rig.pose.bones['Fate_Foot.'+side]
 h=t.bone.head_local.copy();rest=f.bone.head_local.copy();l1=t.bone.length;l2=s.bone.length
 if phase<=support:
  q=phase/support;y=-stride/2+stride*q;lift=0
 else:
  q=(phase-support)/(1-support);y=stride/2-stride*smooth(q);lift=.13*math.sin(math.pi*q)
 target=Vector((rest.x,y,rest.z-root_offset+lift));d=target-h;L=d.length
 if L>=l1+l2-.0001:raise RuntimeError(f'Unreachable ankle target {side} {phase} {L}')
 axis=d.normalized();along=(l1*l1-l2*l2+L*L)/(2*L);height=math.sqrt(max(0,l1*l1-along*along))
 bend=Vector((0,-1,0));bend=(bend-axis*bend.dot(axis)).normalized();k=h+axis*along+bend*height
 t.matrix=frame_matrix(t.bone,h,k-h);bpy.context.view_layer.update()
 s.matrix=frame_matrix(s.bone,k,target-k);bpy.context.view_layer.update()
 f.matrix=Matrix.Translation(target)@f.bone.matrix_local.to_quaternion().to_matrix().to_4x4();bpy.context.view_layer.update()
 for b in (t,s,f):
  b.rotation_mode='QUATERNION';b.keyframe_insert(data_path='rotation_quaternion',frame=scene.frame_current)
 return {'phase':phase,'support':phase<=support,'ankle_goal':tuple(target),'ankle_error_m':(f.head-target).length,'hip':tuple(h),'knee':tuple(k)}
proof=[]
for frame in range(1,18):
 scene.frame_set(frame)
 p=(frame-1)/16
 for b in rig.pose.bones:b.rotation_mode='QUATERNION';b.matrix_basis=Matrix.Identity(4)
 bpy.context.view_layer.update()
 l=leg('L',p%1);r=leg('R',(p+.5)%1)
 # Original authored movement: lean forward without changing pelvis/root
 # or protected IK foot trajectory. Arms oppose the actual leg cycle in
 # world space, not a tiny local twist. Elbows bend naturally toward front.
 from mathutils import Quaternion
 def rotate_world(bone,axis,degrees):
  current=bone.matrix.to_quaternion();q=Quaternion(axis,math.radians(degrees))@current
  bone.matrix=Matrix.Translation(bone.head.copy())@q.to_matrix().to_4x4()
  bpy.context.view_layer.update()
  bone.rotation_mode='QUATERNION';bone.keyframe_insert(data_path='rotation_quaternion',frame=frame)
 spine=rig.pose.bones['Fate_Spine'];chest=rig.pose.bones['Fate_Chest'];head=rig.pose.bones['Fate_Head']
 rotate_world(spine,(1,0,0),lean+1.0*math.cos(4*math.pi*p))
 rotate_world(chest,(0,0,1),twist*math.cos(2*math.pi*p))
 # Head gaze stays independent of chest turn; this is the authored anime
 # presentation, not a change to logical player movement.
 head.matrix=Matrix.Translation(head.head.copy())@head.bone.matrix_local.to_quaternion().to_matrix().to_4x4()
 bpy.context.view_layer.update();head.rotation_mode='QUATERNION';head.keyframe_insert(data_path='rotation_quaternion',frame=frame)
 for side,phase in [('L',p),('R',p+.5)]:
  a=rig.pose.bones['Fate_UpperArm.'+side];e=rig.pose.bones['Fate_ForeArm.'+side]
  sign=1 if side=='L' else -1
  swing=math.cos(2*math.pi*phase)
  upper=Vector((sign*arm_spread,arm_swing*swing,-.88)).normalized()
  a.matrix=frame_matrix(a.bone,a.head.copy(),upper);bpy.context.view_layer.update()
  fore=Quaternion((1,0,0),math.radians(-elbow-6*math.cos(2*math.pi*phase)))@upper
  e.matrix=frame_matrix(e.bone,e.head.copy(),fore);bpy.context.view_layer.update()
  for bone in (a,e):
   bone.rotation_mode='QUATERNION';bone.keyframe_insert(data_path='rotation_quaternion',frame=frame)
  for digit,ang in [('Index',20),('Middle',28),('Ring',32),('Little',36)]:
   for j in (1,2):
    name=f'Fate_{digit}{j}.{side}';b=rig.pose.bones.get(name)
    if b:
     b.rotation_quaternion=Quaternion((1,0,0),math.radians(ang*(1 if j==1 else .7)))
     b.keyframe_insert(data_path='rotation_quaternion',frame=frame)
  thumb=rig.pose.bones.get('Fate_Thumb1.'+side)
  if thumb:
   thumb.rotation_quaternion=Quaternion((1,0,0),math.radians(10))
   thumb.keyframe_insert(data_path='rotation_quaternion',frame=frame)
 proof.append({'frame':frame,'L':l,'R':r})
rig.animation_data.action.name='Fate_Original_Expressive_Jog_Draft'
for f in rig.animation_data.action.fcurves:
 for k in f.keyframe_points:k.interpolation='LINEAR'
# Audit real skin deformations during authored clip before accepting any
# locomotion use. Preserve failures; a precise IK target is not enough.
from mathutils.bvhtree import BVHTree
body=bpy.data.objects['Fate_BaseBody_v01'];vest=bpy.data.objects['Fate_Original_Tailored_Vest'];skirt=bpy.data.objects['Fate_Original_Pleated_Skirt']
def evaltree(o):
 ev=o.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh();m.calc_loop_triangles();v=[a.co.copy() for a in m.vertices];t=[tuple(x.vertices) for x in m.loop_triangles];ev.to_mesh_clear();g=BVHTree.FromPolygons(v,t,all_triangles=True);return g,v,t
def selfpairs(tree,t):
 return len({(i,j) for i,j in tree.overlap(tree) if i<j and not set(t[i])&set(t[j])})
skin_audit=[]
for frame in range(1,18):
 scene.frame_set(frame);bpy.context.view_layer.update()
 b,bv,bt=evaltree(body);v,vv,vt=evaltree(vest);s,sv,st=evaltree(skirt)
 skin_audit.append({'frame':frame,'body_self':selfpairs(b,bt),'vest_self':selfpairs(v,vt),'skirt_self':selfpairs(s,st),'body_vest':len(b.overlap(v)),'body_skirt':len(b.overlap(s)),'layers':len(v.overlap(s))})
(out/'jog-skin-audit.json').write_text(json.dumps(skin_audit,indent=2))
print("Skin/garment candidate failures",sum(any(v for k,v in x.items() if k!='frame') for x in skin_audit),"/",len(skin_audit))
scene.frame_set(1)
bpy.ops.wm.save_as_mainfile(filepath=str(out/'jog-source.blend'))
bpy.ops.export_scene.gltf(filepath=str(out/'jog-source.glb'),export_format='GLB',export_skins=True,export_morph=True,export_morph_normal=False,export_animations=True,export_force_sampling=True,export_frame_range=True,export_optimize_animation_size=False)
(out/'jog-authoring-proof.json').write_text(json.dumps({'original_rig':True,'duration_seconds':duration,'support_fraction':support,'authored_speed_mps':speed,'visual_root_y_m':root_offset,'frames':proof,'max_ankle_goal_error_m':max(f[s]['ankle_error_m'] for f in proof for s in ('L','R')),'native_locomotion_accepted':False,'stride_m':stride,'arm_spread':arm_spread,'arm_swing':arm_swing,'elbow_deg':elbow,'lean_deg':lean,'twist_deg':twist},indent=2))
print('draft analytical ankle candidate',speed,'m/s, max miss',max(f[s]['ankle_error_m'] for f in proof for s in ('L','R')))
