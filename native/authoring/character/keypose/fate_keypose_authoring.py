"""Original Fate 12fps artist key-pose workbench, rotation-only.
Duplicate original rig/skin into independent neutral review scene. Verify
actual original glTF rig rest before interpreting motion quaternions. Preserve
original 24Hz motion clock and exact protected leg tracks in unsigned draft.
"""
bl_info={"name":"Fate Original Key Pose Authoring","author":"Fate Engine technical art","version":(0,2,0),"blender":(4,3,0),"location":"3D View > Sidebar > Fate Motion","category":"Animation"}
import bpy,json,math,hashlib,struct,tempfile,os,shutil,sys,ctypes
from pathlib import Path
from mathutils import Matrix,Vector,Quaternion
from bpy.props import StringProperty,EnumProperty,FloatProperty,PointerProperty
from bpy.types import Operator,Panel,PropertyGroup
PROTECTED={f'Fate_{n}.{s}' for n in ('Foot','Shin','Thigh') for s in ('L','R')}
ALLOWED={'Fate_Spine','Fate_Chest','Fate_Head'}|{f'Fate_{n}.{s}' for n in ('UpperArm','ForeArm','Thumb1','Index1','Index2','Middle1','Middle2','Ring1','Ring2','Little1','Little2') for s in ('L','R')}
GROUPS={
 'spine':['Fate_Spine'],'chest':['Fate_Chest'],'head':['Fate_Head'],
 'arm_L':['Fate_UpperArm.L'],'arm_R':['Fate_UpperArm.R'],
 'elbow_L':['Fate_ForeArm.L'],'elbow_R':['Fate_ForeArm.R'],
 'fingers_L':[f'Fate_{n}.L' for n in ('Thumb1','Index1','Index2','Middle1','Middle2','Ring1','Ring2','Little1','Little2')],
 'fingers_R':[f'Fate_{n}.R' for n in ('Thumb1','Index1','Index2','Middle1','Middle2','Ring1','Ring2','Little1','Little2')]}
VIEW_NAMES=('front','quarter','profile')
ID=Matrix.Identity(4);QID=Quaternion((1,0,0,0))
def need(ok,why):
 if not ok:raise ValueError(why)
def sha(b):return hashlib.sha256(b).hexdigest()
def bytes_file(path,limit):
 p=Path(path)
 need(p.is_file() and not p.is_symlink() and 0<p.stat().st_size<=limit,'Choose bounded regular local original asset')
 return p.read_bytes()
def resolve(value):
 need(value.strip(),'Select required local original asset')
 return Path(bpy.path.abspath(value)).expanduser().resolve()
def strict_json(raw):
 def unique(pairs):
  d={}
  for k,v in pairs:
   need(k not in d,'Duplicate JSON key: '+k);d[k]=v
  return d
 return json.loads(raw,object_pairs_hook=unique)
def xyzw(q):return [q.x,q.y,q.z,q.w]
def quat(row):
 q=Quaternion((row[3],row[0],row[1],row[2]));q.normalize();return q
def qdist(a,b):return 2*math.acos(min(1,max(-1,abs(a.normalized().dot(b.normalized())))))
def unit(q):return all(math.isfinite(x) for x in q) and abs(q.magnitude-1)<2e-4
def baseline(raw):
 d=strict_json(raw)
 need(isinstance(d,dict) and set(d)=={'version','duration_seconds','tracks'} and d['version']==1 and isinstance(d['tracks'],list),'Expected original v1 rotation-only motion JSON')
 duration=d['duration_seconds'];need(type(duration) in (int,float) and math.isfinite(duration) and 0<duration<=10,'Motion duration outside bounded 10-second authoring scope')
 tracks={}
 for t in d['tracks']:
  need(isinstance(t,dict) and set(t)=={'node','rotation_xyzw'} and t['node'] in PROTECTED|ALLOWED and t['node'] not in tracks,'Unknown/duplicate/non-rotation original track')
  a=t['rotation_xyzw'];need(isinstance(a,list) and 3<=len(a)<=241,'Invalid original key count')
  for row in a:
   need(isinstance(row,list) and len(row)==5 and all(type(x) in (int,float) and math.isfinite(x) for x in row),'Invalid native key [time,x,y,z,w]')
   need(abs(sum(x*x for x in row[1:])-1)<=.0002,'Nonunit original motion key')
  tracks[t['node']]=a
 need(PROTECTED<=set(tracks),'All six protected leg/foot tracks required')
 clock=[x[0] for x in tracks['Fate_Foot.L']]
 need(len(clock)%2==1 and abs(clock[0])<1e-7 and abs(clock[-1]-duration)<1e-6 and all(abs(t-i/24)<2e-5 for i,t in enumerate(clock)),'This bounded 12fps editor requires exact original 24Hz clock with even terminal interval')
 need(all([r[0] for r in a]==clock for a in tracks.values()),'Original native tracks must share protected exact clock')
 return d,tracks,clock
def glb_nodes(raw):
 need(len(raw)>=28 and raw[:4]==b'glTF' and struct.unpack_from('<I',raw,4)[0]==2 and struct.unpack_from('<I',raw,8)[0]==len(raw),'Invalid original GLB')
 n,typ=struct.unpack_from('<I4s',raw,12);need(typ==b'JSON' and n<=len(raw)-20,'Original GLB JSON missing')
 d=strict_json(raw[20:20+n]);nodes=d.get('nodes',[]);need(isinstance(nodes,list) and 1<=len(nodes)<=65536,'Invalid GLB nodes')
 by={};parents={}
 for i,x in enumerate(nodes):
  name=x.get('name','')
  if name:by.setdefault(name,[]).append(i)
  for c in x.get('children',[]):
   need(type(c) is int and 0<=c<len(nodes) and c not in parents,'Invalid GLB hierarchy')
   parents[c]=i
 return nodes,by,parents
def rest_signature(rig):
 data=[]
 for b in sorted(rig.data.bones,key=lambda a:a.name):
  data.append([b.name,b.parent.name if b.parent else None,[[float(b.matrix_local[i][j]) for j in range(4)] for i in range(4)]])
 return sha(json.dumps(data,separators=(',',':')).encode())
def verify_rest(rig,glb):
 need(rig.type=='ARMATURE' and rig.name=='Fate_HeadRig_v01','Select actual original Fate_HeadRig_v01')
 need(all(abs(rig.matrix_world[i][j]-ID[i][j])<1e-5 for i in range(4) for j in range(4)),'Expected original rig armature-local world coordinates')
 nodes,by,parents=glb_nodes(glb)
 need(PROTECTED|ALLOWED<=set(rig.data.bones.keys()),'Original named bones missing')
 rests={};maxerr=0.
 for b in rig.data.bones:
  idxs=by.get(b.name,[]);need(len(idxs)==1,'GLB bone name missing or ambiguous: '+b.name)
  i=idxs[0];nd=nodes[i]
  need(i in parents and nodes[parents[i]].get('name')==(b.parent.name if b.parent else rig.name),'GLB hierarchy differs: '+b.name)
  if b.parent is None:continue # original root never animated; child rest match proves supported tracks
  need('matrix' not in nd,'Expected original glTF child joint TRS')
  t=nd.get('translation',[0,0,0]);q=nd.get('rotation',[0,0,0,1]);s=nd.get('scale',[1,1,1])
  need(len(t)==3 and len(q)==4 and len(s)==3 and all(math.isfinite(v) for v in t+q+s),'Invalid GLB rest TRS')
  g=Matrix.Translation(t)@quat(q).to_matrix().to_4x4()@Matrix.Diagonal((*s,1))
  m=b.parent.matrix_local.inverted()@b.matrix_local;err=max(abs(m[i][j]-g[i][j]) for i in range(4) for j in range(4))
  need(err<=.0001,'Original rest matrix differs: '+b.name);maxerr=max(maxerr,err);rests[b.name]=xyzw(quat(q))
 return rests,maxerr
def state(scene):
 need(scene.get('fate_keypose_draft') is True,'Create independent original motion draft first')
 rig=scene.objects.get(scene['fate_keypose_rig'])
 need(rig and rig.type=='ARMATURE','Draft rig missing')
 need(rest_signature(rig)==scene['fate_keypose_rest_sha'],'Rig rest or hierarchy changed after verified setup')
 raw=scene['fate_keypose_baseline_json'].encode('utf-8');need(sha(raw)==scene['fate_keypose_baseline_sha'],'Frozen original baseline changed')
 d,tracks,clock=baseline(raw);rests={k:quat(v) for k,v in json.loads(scene['fate_keypose_native_rests']).items()}
 need(scene.render.fps==12 and abs(scene.render.fps_base-1)<1e-6 and scene.frame_start==1 and scene.frame_end==(len(clock)+1)//2,'Do not change original 12fps inspection frame range/cadence')
 return rig,d,tracks,clock,rests
def original_basis(name,index,tracks,rests):
 q=quat(tracks[name][index][1:]) if name in tracks else rests.get(name,QID)
 return (rests.get(name,QID).inverted()@q).normalized()
def basis_for_frame(rig,index,tracks,rests):
 for b in rig.pose.bones:
  b.rotation_mode='QUATERNION';b.location=(0,0,0);b.scale=(1,1,1);b.rotation_quaternion=original_basis(b.name,index,tracks,rests)
def current_index(scene,clock):
 f=float(scene.frame_current)+float(scene.frame_subframe);need(abs(f-round(f))<1e-6 and 1<=f<=(len(clock)+1)//2,'Choose an exact integer 12fps artist exposure frame')
 return int(round(f))-1
def validate_pose(rig,index,tracks,rests):
 for b in rig.pose.bones:
  need(b.rotation_mode=='QUATERNION' and all(abs(x)<1e-6 for x in b.location) and all(abs(x-1)<1e-6 for x in b.scale),'Rotation-only draft; translation/scale/non-quaternion edit: '+b.name)
  q=b.rotation_quaternion;need(unit(q),'Nonunit authored rotation: '+b.name)
  if b.name not in ALLOWED:need(qdist(q,original_basis(b.name,index,tracks,rests))<.001,'Protected or unsupported joint changed: '+b.name)
def validate_action(rig):
 need(rig.animation_data and rig.animation_data.action and not rig.animation_data.nla_tracks,'Expected independent draft action, no NLA')
 allowed_paths={b.path_from_id('rotation_quaternion') for b in rig.pose.bones if b.name in ALLOWED|PROTECTED}
 for f in rig.animation_data.action.fcurves:
  need(f.data_path in allowed_paths and f.array_index in range(4),'Unsupported animation path in draft: '+f.data_path)
  need(not f.modifiers,'Draft F-curve modifiers are unsupported')
def capture_delta(scene):
 rig,d,tracks,clock,rests=state(scene);validate_action(rig)
 start=current_index(scene,clock)+1
 # A frame change can silently discard an unkeyed artist pose. Detect and
 # restore any such edit; require explicit key commit before publishing.
 saved={b.name:(b.rotation_mode,b.rotation_quaternion.copy(),b.location.copy(),b.scale.copy()) for b in rig.pose.bones}
 scene.frame_set(start);bpy.context.view_layer.update()
 dirty=any(qdist(b.rotation_quaternion,saved[b.name][1])>.001 or (b.location-saved[b.name][2]).length>1e-6 or (b.scale-saved[b.name][3]).length>1e-6 or b.rotation_mode!=saved[b.name][0] for b in rig.pose.bones)
 if dirty:
  for b in rig.pose.bones:
   mode,q,l,s=saved[b.name];b.rotation_mode=mode;b.rotation_quaternion=q;b.location=l;b.scale=s
  bpy.context.view_layer.update()
  raise ValueError('Unkeyed current pose changes: commit selected permitted bones or revert before export')
 offsets={n:[] for n in sorted(ALLOWED)}
 try:
  for k in range(1,scene.frame_end+1):
   scene.frame_set(k);bpy.context.view_layer.update();i=(k-1)*2;validate_pose(rig,i,tracks,rests)
   for n in offsets:
    q=rig.pose.bones[n].rotation_quaternion.copy();base=original_basis(n,i,tracks,rests);delta=(base.inverted()@q).normalized()
    need(qdist(delta,QID)<=math.radians(90),'Authored offset exceeds bounded 90-degree rotation: '+n)
    if offsets[n] and delta.dot(offsets[n][-1])<0:delta.negate()
    offsets[n].append(delta)
 finally:scene.frame_set(start);bpy.context.view_layer.update()
 return rig,d,tracks,clock,rests,offsets
def candidate(scene):
 rig,d,tracks,clock,rests,offsets=capture_delta(scene)
 changed={n for n,a in offsets.items() if any(qdist(q,QID)>.001 for q in a)}
 need(changed,'No distinct authored motion; author a permitted pose first')
 for n in changed:
  need(qdist(offsets[n][0],offsets[n][-1])<.001,'Loop endpoint offset differs: '+n+'; copy first offsets to terminal exposure')
 result=[]
 for t in d['tracks']:
  n=t['node']
  if n not in changed:result.append(t) # preserves exact original protected/unedited values
 def track(n):
  q0=rests[n];a=offsets[n];rows=[];prev=None
  for j,t in enumerate(clock):
   if j%2==0:delta=a[j//2]
   else:delta=a[j//2].slerp(a[j//2+1],.5)
   base=quat(tracks[n][j][1:]) if n in tracks else q0
   q=(base@delta).normalized()
   if prev and q.dot(prev)<0:q.negate()
   prev=q
   rows.append([t,*xyzw(q)])
  return {'node':n,'rotation_xyzw':rows}
 # Preserve baseline ordering, substituting edited tracks at their original slots.
 edited={n:track(n) for n in changed}
 result=[edited.get(t['node'],t) for t in d['tracks']]
 result.extend(edited[n] for n in sorted(changed) if n not in tracks)
 doc={'version':1,'duration_seconds':d['duration_seconds'],'tracks':result}
 outmap={t['node']:t['rotation_xyzw'] for t in result}
 need(all(outmap[n]==tracks[n] for n in PROTECTED),'Protected native leg/foot rows changed')
 need(all([x[0] for x in a]==clock for a in outmap.values()),'Native key clock changed')
 return doc,changed,clock
def publish(src,dst):
 need(not dst.exists() and not dst.is_symlink(),'Output already exists; no overwrite')
 if sys.platform.startswith('linux'):
  l=ctypes.CDLL(None,use_errno=True);f=getattr(l,'renameat2',None);need(f is not None,'Atomic no-replace publish unsupported')
  f.argtypes=[ctypes.c_int,ctypes.c_char_p,ctypes.c_int,ctypes.c_char_p,ctypes.c_uint];f.restype=ctypes.c_int
  code=f(-100,os.fsencode(src),-100,os.fsencode(dst),1)
 elif sys.platform=='darwin':
  l=ctypes.CDLL(None,use_errno=True);f=getattr(l,'renamex_np',None);need(f is not None,'Atomic no-replace publish unsupported')
  f.argtypes=[ctypes.c_char_p,ctypes.c_char_p,ctypes.c_uint];f.restype=ctypes.c_int
  code=f(os.fsencode(src),os.fsencode(dst),4)
 elif os.name=='nt':os.rename(src,dst);return
 else:raise ValueError('Atomic no-replace publish unsupported')
 if code:raise OSError(ctypes.get_errno(),'Atomic no-replace publish failed')
def fresh(value):
 need(value.strip(),'Choose fresh local output directory')
 p=Path(bpy.path.abspath(value)).expanduser().absolute();need(p.parent.is_dir() and not p.exists() and not p.is_symlink(),'Output already exists or parent missing')
 return p
class FATE_MotionSettings(PropertyGroup):
 baseline_path:StringProperty(name='Original Move motion JSON',subtype='FILE_PATH')
 original_glb:StringProperty(name='Exact original native rig GLB',subtype='FILE_PATH')
 group:EnumProperty(name='Actual permitted bone controls',items=[(k,k.replace('_',' '),'Original guard permits these rotations') for k in GROUPS],default='elbow_L')
 axis:EnumProperty(name='Local rotation axis',items=[('X','X','Bone-local X'),('Y','Y','Bone-local Y'),('Z','Z','Bone-local Z')],default='X')
 angle:FloatProperty(name='Artist rotation offset (degrees)',default=5,min=-45,max=45)
 output_dir:StringProperty(name='Fresh review or unsigned draft folder',subtype='DIR_PATH')
class _Op:
 def fail(self,e):self.report({'ERROR'},str(e)[:400]);return {'CANCELLED'}
class FATE_OT_pose_create(_Op,Operator):
 bl_idname='fate_keypose.create';bl_label='Create independent 12fps original motion draft'
 def execute(self,ctx):
  draft=None;source=ctx.scene
  try:
   st=source.fate_keypose;rig=ctx.active_object;need(rig is not None and rig.mode=='OBJECT','Select original rig in Object Mode')
   base_raw=bytes_file(resolve(st.baseline_path),4*1024*1024);d,tracks,clock=baseline(base_raw)
   glb_raw=bytes_file(resolve(st.original_glb),64*1024*1024);rests,err=verify_rest(rig,glb_raw)
   # Validate all source mesh bindings before allocating draft scene.
   meshes=[]
   for o in source.objects:
    if o.type=='MESH' and not o.hide_render and any(m.type=='ARMATURE' and m.object==rig for m in o.modifiers):
     need(len(o.modifiers)==1 and o.modifiers[0].type=='ARMATURE' and (not o.parent or o.parent==rig) and not o.constraints,'Unsupported original skinned preview object dependency: '+o.name)
     meshes.append(o)
   need(meshes,'Original rig has no skinned source meshes')
   draft=bpy.data.scenes.new('Fate Original Keypose Draft — 12fps')
   draft.render.fps=12;draft.render.fps_base=1.;draft.frame_start=1;draft.frame_end=(len(clock)+1)//2
   r=rig.copy();r.data=rig.data.copy();r.animation_data_clear();draft.collection.objects.link(r);r.name='Fate_Original_KeyposeDraftRig';r.matrix_world=rig.matrix_world.copy();r.show_in_front=True
   clay=bpy.data.materials.new('Fate Keypose Neutral Clay');clay.diffuse_color=(.62,.60,.58,1)
   for original in meshes:
    o=original.copy();o.data=original.data.copy();o.animation_data_clear();draft.collection.objects.link(o);o.name=original.name+'_KeyposeDraft'
    if original.parent==rig:o.parent=r
    o.matrix_world=original.matrix_world.copy();o.modifiers[0].object=r;o.hide_render=False;o.hide_viewport=False
    # Neutral motion proof only: no original/guide image or material shader
    # dependency carried into independent draft scene.
    o.data.materials.clear();o.data.materials.append(clay)
    for poly in o.data.polygons:poly.material_index=0
   for b in r.pose.bones:
    b.rotation_mode='QUATERNION';b.lock_location=(True,True,True);b.lock_scale=(True,True,True)
    b.lock_rotation=(b.name not in ALLOWED,)*3;b.lock_rotation_w=b.name not in ALLOWED;b.lock_rotations_4d=True
   draft['fate_keypose_draft']=True;draft['fate_keypose_rig']=r.name;draft['fate_keypose_rest_sha']=rest_signature(r);draft['fate_keypose_baseline_json']=base_raw.decode('utf-8');draft['fate_keypose_baseline_sha']=sha(base_raw);draft['fate_keypose_glb_sha']=sha(glb_raw);draft['fate_keypose_native_rests']=json.dumps(rests);draft['fate_keypose_max_rest_error']=err;draft['fate_keypose_original_rig_bones']=len(rig.data.bones)
   need(ctx.window is not None,'Activate a Blender window to create artist draft scene')
   ctx.window.scene=draft
   restq={n:quat(v) for n,v in rests.items()}
   for k in range(1,draft.frame_end+1):
    draft.frame_set(k);basis_for_frame(r,(k-1)*2,tracks,restq)
    for b in r.pose.bones:
     if b.name in ALLOWED|PROTECTED:b.keyframe_insert(data_path='rotation_quaternion',frame=k)
   action=r.animation_data.action;action.name='Fate Original Artist Exposure Draft'
   for f in action.fcurves:
    for k in f.keyframe_points:k.interpolation='CONSTANT'
   draft.frame_set(1);bpy.context.view_layer.objects.active=r;r.select_set(True);bpy.context.view_layer.update()
   make_cameras(draft,r)
   self.report({'INFO'},'Independent original rig/skin draft created; 12fps key-pose inspection, original native clock preserved on export.')
   return {'FINISHED'}
  except Exception as e:
   # Return to original scene and remove only objects allocated in failed draft.
   if draft is not None:
    if ctx.window and ctx.window.scene==draft:ctx.window.scene=source
    for o in list(draft.objects):bpy.data.objects.remove(o,do_unlink=True)
    bpy.data.scenes.remove(draft)
   return self.fail(e)
def make_cameras(scene,rig):
 # Neutral body silhouette, original skin objects bound to copied rig.
 pts=[o.matrix_world@Vector(p) for o in scene.objects if o.type=='MESH' for p in o.bound_box]
 lo=Vector([min(p[i] for p in pts) for i in range(3)]);hi=Vector([max(p[i] for p in pts) for i in range(3)])
 target=(lo+hi)*.5;extent=max(hi.z-lo.z,hi.x-lo.x,.2)*1.24
 for name,deg in [('front',0),('quarter',45),('profile',90)]:
  data=bpy.data.cameras.new('Fate_Keypose_'+name);o=bpy.data.objects.new('Fate_Keypose_'+name,data);scene.collection.objects.link(o)
  a=math.radians(deg);o.location=target+Vector((math.sin(a),-math.cos(a),0))*max(2.,extent*2)
  o.rotation_euler=(target-o.location).to_track_quat('-Z','Y').to_euler();o.data.type='ORTHO';o.data.ortho_scale=extent;scene['fate_keypose_cam_'+name]=o.name
 scene.camera=scene.objects[scene['fate_keypose_cam_front']]
def controls(ctx):
 rig,d,tracks,clock,rests=state(ctx.scene);names=GROUPS[ctx.scene.fate_keypose.group]
 return rig,[rig.pose.bones[n] for n in names]
def set_selected(ctx,rig,bones):
 if ctx.active_object and ctx.active_object.mode!='OBJECT' and ctx.active_object!=rig:bpy.ops.object.mode_set(mode='OBJECT')
 bpy.ops.object.select_all(action='DESELECT') if rig.mode=='OBJECT' else None
 rig.select_set(True);ctx.view_layer.objects.active=rig
 if rig.mode!='POSE':bpy.ops.object.mode_set(mode='POSE')
 for b in rig.data.bones:b.select=b.name in {x.name for x in bones}
 rig.data.bones.active=bones[0].bone
# Single-step explicit undo belongs to the independent draft, not the original
# rig or Blender global history. Key state is read from the actual F-curves;
# manual unkeyed Pose Mode changes never become the saved "before" state.
UNDO_KEY='fate_keypose_last_change'
def selected_permitted(rig):
 bones=[b for b in rig.pose.bones if b.bone.select]
 need(bones and all(b.name in ALLOWED for b in bones),'Select only permitted torso/elbow/finger joints')
 return bones
def keyed_pose(rig,bone,frame):
 action=rig.animation_data.action;path=bone.path_from_id('rotation_quaternion');values=[]
 for i in range(4):
  f=action.fcurves.find(path,index=i)
  need(f is not None and any(abs(k.co.x-frame)<1e-6 for k in f.keyframe_points),'Missing expected exposure key: '+bone.name)
  values.append(float(next(k.co.y for k in f.keyframe_points if abs(k.co.x-frame)<1e-6)))
 q=Quaternion(values);need(unit(q),'Invalid current keyed quaternion: '+bone.name)
 return q
def write_keys(scene,rig,frame,changes,remember=True):
 validate_action(rig);need(changes and set(changes)<=ALLOWED,'Only permitted selected joints may be keyed')
 before={n:keyed_pose(rig,rig.pose.bones[n],frame) for n in changes}
 for n,q in changes.items():need(unit(q),'Nonunit new quaternion: '+n)
 for n,q in changes.items():
  b=rig.pose.bones[n];b.rotation_quaternion=q;b.keyframe_insert(data_path='rotation_quaternion',frame=frame)
 for n in changes:
  for f in rig.animation_data.action.fcurves:
   if f.data_path==rig.pose.bones[n].path_from_id('rotation_quaternion'):
    for k in f.keyframe_points:
     if abs(k.co.x-frame)<1e-6:k.interpolation='CONSTANT'
 if remember:scene[UNDO_KEY]=json.dumps({'frame':frame,'before':{n:xyzw(q) for n,q in before.items()},'after':{n:xyzw(keyed_pose(rig,rig.pose.bones[n],frame)) for n in changes}})
 bpy.context.view_layer.update()
def invalidate_undo(scene):
 if UNDO_KEY in scene:del scene[UNDO_KEY]
class FATE_OT_pose_reset_selected(_Op,Operator):
 bl_idname='fate_keypose.reset_selected';bl_label='Reset selected keys to original at this exposure'
 def execute(self,ctx):
  try:
   sc=ctx.scene;rig,d,t,c,rest=state(sc);i=current_index(sc,c);validate_pose(rig,i*2,t,rest);bones=selected_permitted(rig)
   write_keys(sc,rig,i+1,{b.name:original_basis(b.name,i*2,t,rest) for b in bones});return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_pose_undo_selected(_Op,Operator):
 bl_idname='fate_keypose.undo_last';bl_label='Undo last Fate key edit at this exposure'
 def execute(self,ctx):
  try:
   sc=ctx.scene;rig,d,t,c,rest=state(sc);i=current_index(sc,c);validate_pose(rig,i*2,t,rest);validate_action(rig)
   need(UNDO_KEY in sc,'No Fate key edit to undo');row=json.loads(sc[UNDO_KEY]);need(row['frame']==i+1,'Return to exposure '+str(row['frame'])+' to undo last Fate key edit')
   need(set(row['before'])==set(row['after']) and set(row['before'])<=ALLOWED,'Invalid undo history')
   for n,q in row['after'].items():
    b=rig.pose.bones[n];expected=quat(q);need(qdist(keyed_pose(rig,b,i+1),expected)<.001 and qdist(b.rotation_quaternion,expected)<.001,'Key or uncommitted pose changed since last Fate edit: '+n)
   # Restore exact stored F-curve key floats. Re-insertion via pose RNA may
   # normalize the quaternion and drift by a few ULP even if orientation is equal.
   for n,q in row['before'].items():
    b=rig.pose.bones[n];path=b.path_from_id('rotation_quaternion');values=(q[3],q[0],q[1],q[2])
    for j,v in enumerate(values):
     f=rig.animation_data.action.fcurves.find(path,index=j);k=next(k for k in f.keyframe_points if abs(k.co.x-(i+1))<1e-6);k.co.y=v;f.update()
   sc.frame_set(i+1);bpy.context.view_layer.update();invalidate_undo(sc);return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_pose_select(_Op,Operator):
 bl_idname='fate_keypose.select_control';bl_label='Select actual permitted rig controls'
 def execute(self,ctx):
  try:r,b=controls(ctx);set_selected(ctx,r,b);return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_pose_rotate_key(_Op,Operator):
 bl_idname='fate_keypose.rotate_key';bl_label='Rotate selected group locally and key this exposure'
 def execute(self,ctx):
  try:
   rig,d,t,c,rest=state(ctx.scene);idx=current_index(ctx.scene,c);r,bones=controls(ctx);q=Quaternion({'X':(1,0,0),'Y':(0,1,0),'Z':(0,0,1)}[ctx.scene.fate_keypose.axis],math.radians(ctx.scene.fate_keypose.angle))
   validate_pose(rig,idx*2,t,rest)
   write_keys(ctx.scene,rig,idx+1,{b.name:(b.rotation_quaternion@q).normalized() for b in bones});return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_pose_commit(_Op,Operator):
 bl_idname='fate_keypose.commit_selected';bl_label='Commit selected permitted pose edits at current exposure'
 def execute(self,ctx):
  try:
   rig,d,t,c,rest=state(ctx.scene);i=current_index(ctx.scene,c);validate_pose(rig,i*2,t,rest)
   selected=selected_permitted(rig)
   write_keys(ctx.scene,rig,i+1,{b.name:b.rotation_quaternion.copy() for b in selected});return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_pose_loop(_Op,Operator):
 bl_idname='fate_keypose.copy_loop';bl_label='Copy first artist offsets to terminal exposure'
 def execute(self,ctx):
  try:
   rig,d,t,c,rest=state(ctx.scene)
   ctx.scene.frame_set(1);bpy.context.view_layer.update();offsets={n:(original_basis(n,0,t,rest).inverted()@rig.pose.bones[n].rotation_quaternion).normalized() for n in ALLOWED}
   ctx.scene.frame_set(ctx.scene.frame_end)
   for n,delta in offsets.items():
    b=rig.pose.bones[n];b.rotation_quaternion=(original_basis(n,len(c)-1,t,rest)@delta).normalized();b.keyframe_insert(data_path='rotation_quaternion',frame=ctx.scene.frame_end)
   invalidate_undo(ctx.scene);return {'FINISHED'}
  except Exception as e:return self.fail(e)
class FATE_OT_pose_step(_Op,Operator):
 bl_idname='fate_keypose.step';bl_label='Step 12fps exposure'
 direction:EnumProperty(items=[('prev','Previous',''),('next','Next','')])
 def execute(self,ctx):
  try:
   r,d,t,c,rest=state(ctx.scene);i=current_index(ctx.scene,c);ctx.scene.frame_set(max(1,min(ctx.scene.frame_end,i+1+(-1 if self.direction=='prev' else 1))));return {'FINISHED'}
  except Exception as e:return self.fail(e)
def pose_landmarks(rig):
 names=['Fate_Spine','Fate_Chest','Fate_Head']+[f'Fate_{x}.{s}' for s in ('L','R') for x in ('UpperArm','ForeArm','Hand','Foot')]
 return {k:list(rig.matrix_world@rig.pose.bones[k].head) for k in names}
class FATE_OT_pose_review(_Op,Operator):
 bl_idname='fate_keypose.review_pair';bl_label='Render current baseline vs authored silhouette (3 views)'
 def execute(self,ctx):
  sc=ctx.scene;root=None;rig=None;action=None
  try:
   rig,d,t,c,rest=state(sc);validate_action(rig);i=current_index(sc,c);validate_pose(rig,i*2,t,rest)
   # Evaluable key commits required; captures cannot silently erase unkeyed edits.
   capture_delta(sc)
   dst=fresh(sc.fate_keypose.output_dir);root=Path(tempfile.mkdtemp(prefix='.fate-motion-review-',dir=dst.parent));ready=root/'ready';ready.mkdir()
   save=(sc.render.engine,sc.camera,sc.render.filepath,sc.render.resolution_x,sc.render.resolution_y,sc.render.resolution_percentage,sc.render.fps)
   sh=sc.display.shading;shsave=(sh.light,sh.color_type,tuple(sh.single_color),sh.show_cavity,sh.show_shadows)
   action=rig.animation_data.action;frame=i+1;receipt={'exposure_index':i,'artist_fps':12,'original_key_index':2*i,'native_clock_seconds':c[2*i],'scope':'actual Blender neutral silhouette, baseline and authored same angle/pose sample; no game/runtime/physical acceptance','views':{}}
   try:
    sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=720;sc.render.resolution_y=720;sc.render.resolution_percentage=100;sh.light='STUDIO';sh.color_type='SINGLE';sh.single_color=(.62,.60,.58);sh.show_cavity=True;sh.show_shadows=True
    for tag in ('baseline','authored'):
     if tag=='baseline':
      rig.animation_data.action=None;basis_for_frame(rig,i*2,t,rest);bpy.context.view_layer.update()
     else:
      rig.animation_data.action=action;sc.frame_set(frame);bpy.context.view_layer.update()
     row={'joint_heads_world_m':pose_landmarks(rig),'images':{}}
     for name in VIEW_NAMES:
      sc.camera=sc.objects[sc['fate_keypose_cam_'+name]];p=ready/(tag+'-'+name+'.png');sc.render.filepath=str(p);bpy.ops.render.render(write_still=True)
      row['images'][name]=sha(p.read_bytes())
     receipt['views'][tag]=row
   finally:
    rig.animation_data.action=action;sc.frame_set(frame)
    sc.render.engine,sc.camera,sc.render.filepath,sc.render.resolution_x,sc.render.resolution_y,sc.render.resolution_percentage,sc.render.fps=save
    sh.light,sh.color_type,sh.single_color,sh.show_cavity,sh.show_shadows=shsave;bpy.context.view_layer.update()
   (ready/'silhouette-review-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');publish(ready,dst);return {'FINISHED'}
  except Exception as e:return self.fail(e)
  finally:
   if root:shutil.rmtree(root,ignore_errors=True)
class FATE_OT_pose_export(_Op,Operator):
 bl_idname='fate_keypose.export_unsigned_motion';bl_label='Export unsigned original-clock rotation draft'
 def execute(self,ctx):
  root=None
  try:
   scene=ctx.scene;doc,changed,clock=candidate(scene);dst=fresh(scene.fate_keypose.output_dir)
   root=Path(tempfile.mkdtemp(prefix='.fate-motion-draft-',dir=dst.parent));ready=root/'ready';ready.mkdir()
   base=scene['fate_keypose_baseline_json'].encode();(ready/'baseline.motion.json').write_bytes(base)
   raw=(json.dumps(doc,indent=2,allow_nan=False)+'\n').encode();(ready/'candidate.motion.json').write_bytes(raw)
   # Editable independent scene only, neutral materials and no guide/source
   # scene dependencies. No original project file overwritten or modified.
   bpy.data.libraries.write(str(ready/'editable-keypose-draft.blend'),{scene},fake_user=True,compress=True)
   receipt={'scope':'unsigned artist motion candidate; rotation-only native-original guard shape; not signed, staged, cooked or physically accepted','baseline_sha256':sha(base),'candidate_sha256':sha(raw),'original_rig_glb_sha256':scene['fate_keypose_glb_sha'],'rest_sha256':scene['fate_keypose_rest_sha'],'verified_max_rest_matrix_error':scene['fate_keypose_max_rest_error'],'artist_exposure_fps':12,'artist_exposure_count':(len(clock)+1)//2,'native_original_key_clock_hz':24,'native_key_count':len(clock),'duration_seconds':doc['duration_seconds'],'protected_leg_tracks_exact':True,'modified_permitted_tracks':sorted(changed),'pose_scale_exported':False,'native_guard_verified':False,'physical_cloth_contact_verified':False,'visual_accepted':False,'runtime_signed':False,'editable_blend_sha256':sha((ready/'editable-keypose-draft.blend').read_bytes())}
   (ready/'motion-authoring-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');publish(ready,dst)
   self.report({'INFO'},'Unsigned original-clock draft created; run existing native guard and actual runtime contact/visual QA separately.')
   return {'FINISHED'}
  except Exception as e:return self.fail(e)
  finally:
   if root:shutil.rmtree(root,ignore_errors=True)
class FATE_PT_keypose(Panel):
 bl_label='Fate Original Key Pose Authoring';bl_idname='FATE_PT_keypose';bl_space_type='VIEW_3D';bl_region_type='UI';bl_category='Fate Motion'
 def draw(self,ctx):
  l=self.layout;sc=ctx.scene;st=sc.fate_keypose
  if not sc.get('fate_keypose_draft'):
   l.label(text='Select actual original rig in Object Mode')
   l.prop(st,'baseline_path');l.prop(st,'original_glb');l.operator('fate_keypose.create')
   l.label(text='Independent draft, source untouched.')
   return
  l.label(text=f'12fps exposure frame {sc.frame_current}/{sc.frame_end}')
  l.label(text='Original native key clock retained (24Hz)')
  row=l.row(align=True);row.operator('fate_keypose.step',text='Previous').direction='prev';row.operator('fate_keypose.step',text='Next').direction='next'
  l.prop(st,'group');l.operator('fate_keypose.select_control')
  l.prop(st,'axis');l.prop(st,'angle');l.operator('fate_keypose.rotate_key');l.operator('fate_keypose.commit_selected');l.operator('fate_keypose.copy_loop')
  row=l.row(align=True);row.operator('fate_keypose.reset_selected');row.operator('fate_keypose.undo_last')
  if UNDO_KEY in sc:
   info=json.loads(sc[UNDO_KEY]);l.label(text=f"Undo available at exposure {info['frame']} ({len(info['before'])} joints)")
  l.label(text='Hand = permitted finger/thumb bones only')
  l.label(text='Wrist/legs/root/scale are protected here')
  l.prop(st,'output_dir');l.operator('fate_keypose.review_pair');l.operator('fate_keypose.export_unsigned_motion')
  l.label(text='No pose-scale profile for original rig')
  l.label(text='No runtime signing / physics / art acceptance')
classes=(FATE_MotionSettings,FATE_OT_pose_create,FATE_OT_pose_select,FATE_OT_pose_rotate_key,FATE_OT_pose_commit,FATE_OT_pose_reset_selected,FATE_OT_pose_undo_selected,FATE_OT_pose_loop,FATE_OT_pose_step,FATE_OT_pose_review,FATE_OT_pose_export,FATE_PT_keypose)
def register():
 for c in classes:bpy.utils.register_class(c)
 bpy.types.Scene.fate_keypose=PointerProperty(type=FATE_MotionSettings)
def unregister():
 del bpy.types.Scene.fate_keypose
 for c in reversed(classes):bpy.utils.unregister_class(c)
if __name__=='__main__':register()
