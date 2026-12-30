"""Standalone draft library reload proof; no original rig/GLB required."""
import bpy,sys,json,hashlib,importlib.util
from pathlib import Path
args=sys.argv[sys.argv.index('--')+1:]
assert len(args)==2,'Usage: blender -b editable-keypose-draft.blend --python test_reopen_keypose_authoring.py -- CANDIDATE_SHA NEW_RECEIPT_JSON'
expected,dst=args
spec=importlib.util.spec_from_file_location('fate_keypose_authoring',Path(__file__).with_name('fate_keypose_authoring.py'));m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);m.register()
scene=next(s for s in bpy.data.scenes if s.get('fate_keypose_draft'))
bpy.context.window.scene=scene
rig,*_=m.state(scene)
doc,changed,clock=m.candidate(scene)
raw=(json.dumps(doc,indent=2,allow_nan=False)+'\n').encode();digest=hashlib.sha256(raw).hexdigest()
assert digest==expected,digest
assert len(rig.pose.bones)==38
assert len([o for o in scene.objects if o.type=='MESH'])==49
assert not [i for i in bpy.data.images if i.source in {'FILE','TILED'} or i.packed_file]
r={'standalone_blend_reopened':True,'candidate_sha256':digest,'bones':len(rig.pose.bones),'skinned_meshes':49,'external_or_packed_art_images':0,'original_source_glb_required_on_reopen':False,'native_key_count':len(clock),'visual_accepted':False}
with Path(dst).open('x') as f:json.dump(r,f,indent=2);f.write('\n')
print('PASS standalone key-pose scene exact candidate',r)
