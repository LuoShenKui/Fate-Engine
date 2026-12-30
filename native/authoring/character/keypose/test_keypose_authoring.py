"""Real original B05 rig + actual B25 native GLB/Move baseline; synthetic artist
rotation edits demonstrate tool correctness, not accepted animation/art."""
import bpy,sys,json,hashlib,importlib.util,math
from pathlib import Path
from mathutils import Quaternion
args=sys.argv[sys.argv.index('--')+1:]
if len(args)!=3:raise ValueError('Usage: blender -b original.blend --python test_keypose_authoring.py -- ORIGINAL_GLB BASELINE_MOTION FRESH_OUTPUT')
glb,base,out=map(lambda x:Path(x).resolve(),args);out.mkdir(parents=True,exist_ok=False)
original_blend=Path(bpy.data.filepath);original_digest=hashlib.sha256(original_blend.read_bytes()).hexdigest();baseline_digest=hashlib.sha256(base.read_bytes()).hexdigest()
spec=importlib.util.spec_from_file_location('fate_keypose_authoring',Path(__file__).with_name('fate_keypose_authoring.py'));m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);m.register()
original=bpy.context.scene;orig_rig=original.objects['Fate_HeadRig_v01']
orig_sig=m.rest_signature(orig_rig)
orig_pose={b.name:tuple(b.matrix_basis) for b in orig_rig.pose.bones};orig_action=orig_rig.animation_data.action if orig_rig.animation_data else None
orig_materials={o.name:[mat.name if mat else None for mat in o.data.materials] for o in original.objects if o.type=='MESH'}
orig_vertices={o.name:hashlib.sha256(repr([tuple(v.co) for v in o.data.vertices]).encode()).hexdigest() for o in original.objects if o.type=='MESH'}
bpy.ops.object.select_all(action='DESELECT');orig_rig.select_set(True);bpy.context.view_layer.objects.active=orig_rig
original.fate_keypose.baseline_path=str(base);original.fate_keypose.original_glb=str(glb)
assert bpy.ops.fate_keypose.create()=={'FINISHED'}
scene=bpy.context.scene;assert scene!=original and scene.get('fate_keypose_draft')
rig,d,t,clock,rests=m.state(scene)
assert len(rig.data.bones)==38 and len(clock)==17 and scene.frame_end==9 and scene.render.fps==12
assert m.rest_signature(rig)==orig_sig and rig.data!=orig_rig.data
mesh_count=len([o for o in scene.objects if o.type=='MESH']);assert mesh_count==49
assert all(o.modifiers[0].object==rig for o in scene.objects if o.type=='MESH')
assert all(len(o.data.materials)==1 and o.data.materials[0].name.startswith('Fate Keypose Neutral Clay') for o in scene.objects if o.type=='MESH')
# Actual Blender pose basis reproduces original glTF absolute local quaternion
# at each artist exposure, including all protected legs.
for k in range(1,10):
 scene.frame_set(k);bpy.context.view_layer.update()
 for n,rows in t.items():
  q=(rests[n]@rig.pose.bones[n].rotation_quaternion).normalized()
  assert m.qdist(q,m.quat(rows[(k-1)*2][1:]))<.0015,(n,k)
scene.frame_set(3)
try:m.candidate(scene);raise AssertionError('unchanged baseline must reject')
except ValueError as e:assert 'No distinct' in str(e)
# Use actual explicit artist-facing control operators, not direct action synthesis.
st=scene.fate_keypose
def rotate(group,angle,axis='X'):
 st.group=group;st.angle=angle;st.axis=axis
 assert bpy.ops.fate_keypose.select_control()=={'FINISHED'}
 assert bpy.ops.fate_keypose.rotate_key()=={'FINISHED'}
rotate('elbow_L',20);rotate('elbow_R',18);rotate('fingers_L',12)
# Native pose mode manual edit then explicit selected commit.
st.group='arm_L';assert bpy.ops.fate_keypose.select_control()=={'FINISHED'}
b=rig.pose.bones['Fate_UpperArm.L'];b.rotation_quaternion=(b.rotation_quaternion@Quaternion((0,0,1),math.radians(-8))).normalized()
assert bpy.ops.fate_keypose.commit_selected()=={'FINISHED'}
# Actual artist exposure stepping, torso and head controls.
assert bpy.ops.fate_keypose.step(direction='next')=={'FINISHED'};assert scene.frame_current==4
rotate('chest',5)
assert bpy.ops.fate_keypose.step(direction='next')=={'FINISHED'};assert scene.frame_current==5
rotate('head',4,'Z')
# Protected key tampering negative.
scene.frame_set(3);b=rig.pose.bones['Fate_Foot.L'];orig=m.original_basis(b.name,4,t,rests)
b.rotation_quaternion=(orig@Quaternion((1,0,0),.12)).normalized();b.keyframe_insert(data_path='rotation_quaternion',frame=3)
try:m.candidate(scene);raise AssertionError('protected leg must reject')
except ValueError as e:assert 'Protected' in str(e)
b.rotation_quaternion=orig;b.keyframe_insert(data_path='rotation_quaternion',frame=3)
# Unsupported scale animation negative, no art pose-scale profile emitted.
b=rig.pose.bones['Fate_ForeArm.L'];b.scale=(1.1,1,1);b.keyframe_insert(data_path='scale',frame=3)
try:m.candidate(scene);raise AssertionError('scale must reject')
except ValueError as e:assert 'Unsupported animation path' in str(e)
# Remove test-only injected curves and restore valid pose.
act=rig.animation_data.action
for f in list(act.fcurves):
 if f.data_path==b.path_from_id('scale'):act.fcurves.remove(f)
b.scale=(1,1,1);scene.frame_set(3)
# Unkeyed pose should not be silently exported/discarded.
st.group='elbow_L';assert bpy.ops.fate_keypose.select_control()=={'FINISHED'};b=rig.pose.bones['Fate_ForeArm.L'];b.rotation_quaternion=(b.rotation_quaternion@Quaternion((1,0,0),.07)).normalized();unkeyed=b.rotation_quaternion.copy()
try:m.candidate(scene);raise AssertionError('unkeyed pose edit should reject')
except ValueError as e:assert 'Unkeyed' in str(e)
assert m.qdist(b.rotation_quaternion,unkeyed)<.001
assert bpy.ops.fate_keypose.commit_selected()=={'FINISHED'}
# Endpoint coherence is explicit rather than silently smoothing a loop.
scene.frame_set(1);rotate('head',3,'Y')
try:m.candidate(scene);raise AssertionError('asymmetric loop endpoint should reject')
except ValueError as e:assert 'Loop endpoint' in str(e)
assert bpy.ops.fate_keypose.copy_loop()=={'FINISHED'};assert scene.frame_current==9
scene.frame_set(3)
doc,changed,clock2=m.candidate(scene);assert {'Fate_Head','Fate_ForeArm.L','Fate_ForeArm.R','Fate_Chest','Fate_UpperArm.L'}<=changed
assert clock2==clock
# Actual same-camera Workbench neutral baseline vs artist pose pairs.
st.output_dir=str(out/'review')
assert bpy.ops.fate_keypose.review_pair()=={'FINISHED'}
review=json.loads((out/'review/silhouette-review-receipt.json').read_text());assert review['exposure_index']==2 and len(review['views']['baseline']['images'])==3 and len(review['views']['authored']['images'])==3
# Artist preview is not claimed better; evidence must be visibly distinct and
# actual elbow/hand position changes measured on the original rig.
assert any(review['views']['baseline']['images'][k]!=review['views']['authored']['images'][k] for k in ('front','quarter','profile'))
import numpy as np
deltas={k:float(np.linalg.norm(np.array(v)-np.array(review['views']['baseline']['joint_heads_world_m'][k]))) for k,v in review['views']['authored']['joint_heads_world_m'].items()}
assert deltas['Fate_Hand.L']>.001 and deltas['Fate_Foot.L']<1e-5
# Actual unsigned export preserves every protected row and exact clock.
st.output_dir=str(out/'motion-draft')
assert bpy.ops.fate_keypose.export_unsigned_motion()=={'FINISHED'}
bdoc=json.loads((out/'motion-draft/baseline.motion.json').read_text());cdoc=json.loads((out/'motion-draft/candidate.motion.json').read_text())
bm={x['node']:x['rotation_xyzw'] for x in bdoc['tracks']};cm={x['node']:x['rotation_xyzw'] for x in cdoc['tracks']}
assert all(cm[n]==bm[n] for n in m.PROTECTED) and all([x[0] for x in rows]==clock for rows in cm.values()) and cdoc['duration_seconds']==bdoc['duration_seconds']
assert all(n in cm for n in bm)
assert hashlib.sha256(original_blend.read_bytes()).hexdigest()==original_digest and hashlib.sha256(base.read_bytes()).hexdigest()==baseline_digest
assert m.rest_signature(orig_rig)==orig_sig and (orig_rig.animation_data.action if orig_rig.animation_data else None)==orig_action
assert all(tuple(b.matrix_basis)==orig_pose[b.name] for b in orig_rig.pose.bones)
for o in original.objects:
 if o.type=='MESH':
  assert [mat.name if mat else None for mat in o.data.materials]==orig_materials[o.name]
  assert hashlib.sha256(repr([tuple(v.co) for v in o.data.vertices]).encode()).hexdigest()==orig_vertices[o.name]
receipt={'original_rig_bones':len(rig.data.bones),'independent_skinned_mesh_copies':mesh_count,'original_native_glb_sha256':hashlib.sha256(glb.read_bytes()).hexdigest(),'protected_leg_rows_exact':True,'native_clock_exact':True,'original_source_file_pose_mesh_material_unchanged':True,'actual_permitted_pose_edits':sorted(changed),'actual_silhouette_view_pairs':3,'actual_joint_delta_m':deltas,'native_guard_required':True,'runtime_physics_or_art_accepted':False,'tests':['all 9 artist exposure frames reconstruct native original glTF track orientation','unchanged candidate rejected','actual permitted elbow/arm/chest/head/finger key controls','protected leg edit rejected','injected scale FCurve rejected','unkeyed pose rejected/restored','loop endpoint offset mismatch rejected','actual same-camera neutral review changed arm silhouette with exact protected foot position','exact unsigned original clock and protected rows export','original file/in-memory rig/mesh/material unchanged']}
(out/'test-receipt.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt,indent=2))
