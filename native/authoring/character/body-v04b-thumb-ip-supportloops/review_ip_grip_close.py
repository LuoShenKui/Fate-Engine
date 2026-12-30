"""Actual close original vs rejected Grip2 hand silhouettes on same offline
fullrun source (skin only at key1; no native render, visual acceptance false).
"""
import bpy,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
args=sys.argv[sys.argv.index('--')+1:];out=Path(args[0]);v04=len(args)==2 and args[1]=='--v04b';out.mkdir(parents=True,exist_ok=False);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source=sha(bpy.data.filepath)
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_grip_study'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];body=sc.objects['Fate_OriginalBody_Authoring_v04b_UNAPPROVED' if v04 else 'Fate_OriginalBody_Authoring_v03_UNAPPROVED'];grip=rig.animation_data.action;old=grip if v04 else bpy.data.actions[sc['source_fullrun_action_name']];sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=420;sc.render.resolution_y=420;sc.render.resolution_percentage=100;sh=sc.display.shading;sh.light='STUDIO';sh.color_type='SINGLE';sh.single_color=(.62,.60,.58);sh.show_cavity=True;sh.show_shadows=True
for o in sc.objects:
 if o.type=='MESH':o.hide_render=o!=body
body.hide_render=False;body.hide_viewport=False;body.hide_set(False)
data=bpy.data.cameras.new('Grip close source diagnostic');cam=bpy.data.objects.new('Grip close source diagnostic',data);sc.collection.objects.link(cam);data.type='ORTHO';data.ortho_scale=.18;data.clip_start=.001;sc.camera=cam;images={}
# Same wrist world and camera by construction (digit-only pose change).
rig.animation_data.action=old;sc.frame_set(1);bpy.context.view_layer.update();cam_defs={}
for side,sgn in [('L',-1),('R',1)]:
 H=rig.pose.bones['Fate_Hand.'+side].matrix.copy();target=H@Vector((0,.075,.005));direction=(H.to_3x3()@Vector((sgn*.5,-.10,.65))).normalized();location=target+direction*.27;rot=(target-location).to_track_quat('-Z','Y').to_euler();cam_defs[side]=(location,rot)
for label,act in ([('v04b-grip2-selected',grip)]if v04 else [('original',old),('grip2-rejected',grip)]):
 rig.animation_data.action=act;sc.frame_set(1);bpy.context.view_layer.update()
 for side,(location,rot)in cam_defs.items():
  cam.location=location;cam.rotation_euler=rot;p=out/f'{label}-{side}-close.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);images[p.name]=sha(p)
assert source==sha(bpy.data.filepath)
(out/'review-receipt.json').write_text(json.dumps({'scope':'actual neutral clay same original wrist-local hand camera; original/Grip2 V03 or selected Grip2 V04b source support topology; no native or art acceptance','source_private_grip2_sha256':source,'actual_images_sha256':images},indent=2)+'\n');print('DONE true grip close',len(images))
