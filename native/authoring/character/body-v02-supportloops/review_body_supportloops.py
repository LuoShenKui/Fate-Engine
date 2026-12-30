"""Actual same-camera original/candidate neutral clay and elbow close view.
No visual acceptance, private renders only. No source changes/saving.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector
out=Path(sys.argv[sys.argv.index('--')+1]);out.mkdir(parents=True,exist_ok=False)
sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source_sha=sha(bpy.data.filepath)
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_body_v02'));bpy.context.window.scene=sc
rig=sc.objects[sc['fate_keypose_rig']];old=next(o for o in sc.objects if o.name.startswith('Fate_BaseBody_v01_KeyposeDraft'));new=sc.objects['Fate_OriginalBody_Authoring_v02_UNAPPROVED'];cams={v:next(o for o in sc.objects if o.type=='CAMERA'and o.name.startswith('Fate_Keypose_'+v))for v in ('front','profile')}
sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=420;sc.render.resolution_y=420;sc.render.resolution_percentage=100;sh=sc.display.shading;sh.light='STUDIO';sh.color_type='SINGLE';sh.single_color=(.62,.60,.58);sh.show_cavity=True;sh.show_shadows=True
orig_visibility={o.name:(o.hide_render,o.hide_viewport,o.hide_get())for o in sc.objects if o.type=='MESH'}
images={};data=bpy.data.cameras.new('Diagnostic elbow close camera');close=bpy.data.objects.new('Diagnostic elbow close camera',data);sc.collection.objects.link(close);data.type='ORTHO';data.ortho_scale=.40
for f in (1,9):
 sc.frame_set(f);bpy.context.view_layer.update();
 for tag,obj,other in [('original',old,new),('candidate',new,old)]:
  obj.hide_viewport=False;obj.hide_set(False);obj.hide_render=False;other.hide_render=True;other.hide_viewport=True;bpy.context.view_layer.update()
  for view,c in cams.items():
   sc.camera=c;p=out/f'{tag}-{f:02d}-{view}.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);images[p.name]=sha(p)
# One close actual elbow/shoulder skin-only comparison at tight elbow pose.
sc.frame_set(1);bpy.context.view_layer.update();target=(rig.pose.bones['Fate_UpperArm.L'].head+rig.pose.bones['Fate_ForeArm.L'].tail)*.5;close.location=target+Vector((1.5,-.4,.05));close.rotation_euler=(target-close.location).to_track_quat('-Z','Y').to_euler();sc.camera=close
for tag,obj,other in [('original',old,new),('candidate',new,old)]:
 for o in sc.objects:
  if o.type=='MESH':o.hide_render=o!=obj
 obj.hide_viewport=False;obj.hide_set(False);other.hide_viewport=True;bpy.context.view_layer.update()
 p=out/f'{tag}-01-shoulder-elbow-skin-close.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);images[p.name]=sha(p)
assert source_sha==sha(bpy.data.filepath)
(out/'review-receipt.json').write_text(json.dumps({'scope':'actual B05 neutral clay same camera full body front/profile at offline native keys1 and9, plus skin-only shoulder/elbow close camera at key1. No new art, native render or physical acceptance','source_private_study_sha256':source_sha,'actual_images_sha256':images,'source_unchanged':True,'visual_accepted':False},indent=2)+'\n');print('DONE private real comparison',len(images))
