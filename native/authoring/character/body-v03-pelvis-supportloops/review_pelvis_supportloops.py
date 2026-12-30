"""Actual neutral-clay same-camera Body-v02/v03 geometry diagnostic.
Private renders only. Waist-level front/profile, no low-angle views or art claims.
"""
import bpy,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
out=Path(sys.argv[sys.argv.index('--')+1]);out.mkdir(parents=True,exist_ok=False);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source=sha(bpy.data.filepath)
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_body_v03'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];old=sc.objects['Fate_OriginalBody_Authoring_v02_UNAPPROVED'];new=sc.objects['Fate_OriginalBody_Authoring_v03_UNAPPROVED'];cams={v:next(o for o in sc.objects if o.type=='CAMERA'and o.name.startswith('Fate_Keypose_'+v))for v in ('front','profile')}
sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=420;sc.render.resolution_y=420;sc.render.resolution_percentage=100;sh=sc.display.shading;sh.light='STUDIO';sh.color_type='SINGLE';sh.single_color=(.62,.60,.58);sh.show_cavity=True;sh.show_shadows=True;images={}
data=bpy.data.cameras.new('Technical pelvis geometry camera');close=bpy.data.objects.new('Technical pelvis geometry camera',data);sc.collection.objects.link(close);data.type='ORTHO';data.ortho_scale=.52
# Native key6 near old high inversion phase. Whole-body clothed same camera,
# then skin-only geometric crop at waist-height, no low-angle views.
sc.frame_set(6);bpy.context.view_layer.update()
for tag,obj,other in [('v02',old,new),('v03',new,old)]:
 obj.hide_viewport=False;obj.hide_set(False);obj.hide_render=False;other.hide_render=True;other.hide_viewport=True;bpy.context.view_layer.update()
 for view,c in cams.items():
  sc.camera=c;p=out/f'{tag}-06-{view}.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);images[p.name]=sha(p)
# Technical close body mesh only: camera looks horizontally at hip/upper thigh,
# actual geometry, no character likeness, cloth, hair or textures in frame.
sc.frame_set(6);bpy.context.view_layer.update();target=rig.pose.bones['Fate_Pelvis'].head+Vector((0,0,-.06))
for view,direction in [('front',Vector((0,-1.5,0))),('profile',Vector((1.5,0,0)))]:
 close.location=target+direction;close.rotation_euler=(target-close.location).to_track_quat('-Z','Y').to_euler();sc.camera=close
 for tag,obj,other in [('v02',old,new),('v03',new,old)]:
  for o in sc.objects:
   if o.type=='MESH':o.hide_render=o!=obj
  obj.hide_viewport=False;obj.hide_set(False);other.hide_viewport=True;bpy.context.view_layer.update();p=out/f'{tag}-06-pelvis-topology-{view}.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);images[p.name]=sha(p)
assert source==sha(bpy.data.filepath)
(out/'review-receipt.json').write_text(json.dumps({'scope':'actual B05-derived v02/v03 neutral-clay same-camera full body at offline native key6 and waist-height body topology close, geometry diagnostic only','source_private_study_sha256':source,'actual_images_sha256':images,'source_unchanged':True,'visual_accepted':False},indent=2)+'\n');print('DONE real private comparison',len(images))
