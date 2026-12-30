"""Actual installed additive 0.6 extension on owner-authorized standalone original draft."""
import bpy,addon_utils,importlib,hashlib,json,sys
from pathlib import Path
from mathutils import Quaternion
args=sys.argv[sys.argv.index('--')+1:];expected,output=args
module='bl_ext.fate_local.fate_authoring';assert addon_utils.check(module)==(True,True)
ext=importlib.import_module(module);m=ext.motion
for x in ('fate_art_studio','fate_pigment','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark'):assert hasattr(bpy.types.Scene,x)
scene=next(s for s in bpy.data.scenes if s.get('fate_keypose_draft'));bpy.context.window.scene=scene
rig,d,t,c,rest=m.state(scene)
def digest():
 doc,*_=m.candidate(scene);return hashlib.sha256((json.dumps(doc,indent=2,allow_nan=False)+'\n').encode()).hexdigest()
assert digest()==expected
scene.frame_set(3);st=scene.fate_keypose;st.group='elbow_L';bpy.ops.fate_keypose.select_control()
key0=m.keyed_pose(rig,rig.pose.bones['Fate_ForeArm.L'],3)
assert m.qdist(key0,m.original_basis('Fate_ForeArm.L',4,t,rest))>.01
assert bpy.ops.fate_keypose.reset_selected()=={'FINISHED'}
assert m.qdist(m.keyed_pose(rig,rig.pose.bones['Fate_ForeArm.L'],3),m.original_basis('Fate_ForeArm.L',4,t,rest))<.001
assert digest()!=expected
assert bpy.ops.fate_keypose.undo_last()=={'FINISHED'};assert digest()==expected
assert m.UNDO_KEY not in scene
# Manual select permitted joint and explicit commit plus undo recovers actual previous keys.
b=rig.pose.bones['Fate_ForeArm.L'];b.rotation_quaternion=(b.rotation_quaternion@Quaternion((0,0,1),.07)).normalized()
assert bpy.ops.fate_keypose.commit_selected()=={'FINISHED'};assert digest()!=expected
assert bpy.ops.fate_keypose.undo_last()=={'FINISHED'};assert digest()==expected
# Explicit non-permitted selected foot rejected before mutation.
for b in rig.data.bones:b.select=b.name=='Fate_Foot.L'
try:res=bpy.ops.fate_keypose.reset_selected();assert res=={'CANCELLED'}
except RuntimeError as e:assert 'permitted' in str(e)
assert digest()==expected
# Record last edit and require exact original exposure and unchanged key for undo.
st.group='elbow_L';bpy.ops.fate_keypose.select_control();st.angle=4
assert bpy.ops.fate_keypose.rotate_key()=={'FINISHED'};scene.frame_set(4)
try:res=bpy.ops.fate_keypose.undo_last();assert res=={'CANCELLED'}
except RuntimeError as e:assert 'Return to exposure' in str(e)
scene.frame_set(3)
assert bpy.ops.preferences.addon_disable(module=module)=={'FINISHED'}
for x in ('fate_art_studio','fate_pigment','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark'):assert not hasattr(bpy.types.Scene,x)
assert bpy.ops.preferences.addon_enable(module=module)=={'FINISHED'}
for x in ('fate_art_studio','fate_pigment','fate_handoff','fate_keypose','fate_garment','fate_retopo_role','fate_retopo_landmark'):assert hasattr(bpy.types.Scene,x)
assert m.UNDO_KEY in scene and bpy.ops.fate_keypose.undo_last()=={'FINISHED'};assert digest()==expected
source=Path(bpy.data.filepath)
r={'actual_installed_version':'0.6.0','all_prior_panels_registered':True,'actual_private_original_draft_reopen':True,'key_reset_and_undo_exact_candidate_digest':expected,'manual_pose_commit_undo_exact':True,'protected_selected_reset_rejected':True,'wrong_exposure_undo_rejected':True,'addon_disable_enable_history_preserved':True,'private_original_asset_bundled':False,'source_blend_unmodified_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),'physical_visual_or_runtime_signed':False}
with Path(output).open('x') as f:json.dump(r,f,indent=2);f.write('\n')
print('PASS',r)
