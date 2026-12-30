"""Actual matched neutral/runner hand close and whole-body key silhouettes.
Only artist shape key geometry changes. Private source image hashes only.
"""
import bpy,sys,json,hashlib
from pathlib import Path
from mathutils import Vector,Quaternion
out=Path(sys.argv[sys.argv.index('--')+1]);out.mkdir(parents=True,exist_ok=False);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source=sha(bpy.data.filepath)
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_handart_v05'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];old=sc.objects['Fate_OriginalBody_Authoring_v04b_UNAPPROVED'];new=sc.objects['Fate_OriginalBody_HandArt_v05_UNAPPROVED'];action=rig.animation_data.action
sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=420;sc.render.resolution_y=420;sc.render.resolution_percentage=100;sh=sc.display.shading;sh.light='STUDIO';sh.color_type='SINGLE';sh.single_color=(.62,.60,.58);sh.show_cavity=True;sh.show_shadows=True
orig_render={o.name:o.hide_render for o in sc.objects if o.type=='MESH'};images={}
# Close same wrist-local framing from a palm-oblique angle, both sides;
# actual neutral hands and selected runner grip at key1. No color tint, no
# invented nails; subtle shape only. Source silhouette and shading both real.
data=bpy.data.cameras.new('Actual hand sculpt close camera');cam=bpy.data.objects.new('Actual hand sculpt close camera',data);sc.collection.objects.link(cam);data.type='ORTHO';data.ortho_scale=.18;data.clip_start=.001;sc.camera=cam
for pose in ('neutral','runner_grip'):
 if pose=='neutral':
  rig.animation_data.action=None
  for b in rig.pose.bones:b.rotation_mode='QUATERNION';b.rotation_quaternion=Quaternion((1,0,0,0));b.location=(0,0,0);b.scale=(1,1,1)
 else:rig.animation_data.action=action;sc.frame_set(1)
 bpy.context.view_layer.update();cameras={}
 for side,sgn in [('L',-1),('R',1)]:
  H=rig.pose.bones['Fate_Hand.'+side].matrix.copy();target=H@Vector((0,.075,.005));direction=(H.to_3x3()@Vector((sgn*.50,-.10,.65))).normalized();location=target+direction*.27;rotation=(target-location).to_track_quat('-Z','Y').to_euler();cameras[side]=(location,rotation)
 for tag,obj,other in [('original',old,new),('sculpt',new,old)]:
  for o in sc.objects:
   if o.type=='MESH':o.hide_render=o!=obj
  obj.hide_viewport=False;obj.hide_set(False);other.hide_viewport=True;bpy.context.view_layer.update()
  for side,(location,rot)in cameras.items():
   cam.location=location;cam.rotation_euler=rot;p=out/f'{tag}-{pose}-{side}-close.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);images[p.name]=sha(p)
# Same whole-body key silhouettes for selected actual runner pose, front,
# profile and rear. Original shoulders/costume/head remain explicitly same.
rig.animation_data.action=action;sc.frame_set(1);bpy.context.view_layer.update();sc.render.resolution_x=360;sc.render.resolution_y=360
cams={v:next(o for o in sc.objects if o.type=='CAMERA'and o.name.startswith('Fate_Keypose_'+v))for v in ('front','profile')};front=cams['front'];rd=front.data.copy();rear=bpy.data.objects.new('HandArt rear',rd);sc.collection.objects.link(rear);rear.location=(front.location.x,-front.location.y,front.location.z);fw=front.rotation_euler.to_matrix()@Vector((0,0,-1));rear.rotation_euler=Vector((fw.x,-fw.y,fw.z)).to_track_quat('-Z','Y').to_euler();cams['rear']=rear
for tag,obj,other in [('original',old,new),('sculpt',new,old)]:
 for o in sc.objects:
  if o.type=='MESH':o.hide_render=orig_render.get(o.name,True)
 obj.hide_render=False;obj.hide_viewport=False;obj.hide_set(False);other.hide_render=True;other.hide_viewport=True;bpy.context.view_layer.update()
 for view,c in cams.items():
  sc.camera=c;p=out/f'{tag}-runner-{view}.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);images[p.name]=sha(p)
assert sha(bpy.data.filepath)==source
(out/'review-receipt.json').write_text(json.dumps({'scope':'actual same-camera original V04b and independent artist hand shape key, neutral and selected grip close both hands, whole-body same runner key front/profile/rear; neutral-clay Blender, no native or art acceptance','source_private_sculpt_sha256':source,'actual_images_sha256':images,'source_unchanged':True,'visual_accepted':False},indent=2)+'\n');print('DONE true same camera hand and body review',len(images))
