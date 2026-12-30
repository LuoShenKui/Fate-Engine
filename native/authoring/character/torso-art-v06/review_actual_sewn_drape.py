"""Actual rejected welded drape geometry, private neutral same C cameras.
No accepted seam closure, dynamic motion or native render claimed.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector,Quaternion
out=Path(sys.argv[sys.argv.index('--')+1]);out.mkdir(parents=True,exist_ok=False);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source=sha(bpy.data.filepath)
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_panel_sewing_draft'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];rig.animation_data.action=None
for b in rig.pose.bones:b.rotation_mode='QUATERNION';b.rotation_quaternion=Quaternion();b.scale=(1,1,1);b.location=(0,0,0)
body=sc.objects['Fate_OriginalBody_ShoulderArt_v06_UNAPPROVED'];weld=sc.objects['Fate_SewnDrapeWeldedPreview_UNAPPROVED'];assert len(weld.data.vertices)==488 and len(weld.data.polygons)==864
for o in sc.objects:
 if o.type!='MESH':continue
 show=o in (body,weld)or ('KeyposeDraft' in o.name and not any(x in o.name for x in ('BaseBody','Tailored_Vest','Original_Collar','Original_Bow','Sewing exact collision')))
 o.hide_render=not show;o.hide_viewport=not show;o.hide_set(not show)
bpy.context.view_layer.update();sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=420;sc.render.resolution_y=420;sc.render.resolution_percentage=100;sh=sc.display.shading;sh.light='STUDIO';sh.color_type='SINGLE';sh.single_color=(.62,.60,.58);sh.show_cavity=True;sh.show_shadows=True
d=bpy.data.cameras.new('Actual drape same C camera');cam=bpy.data.objects.new('Actual drape same C camera',d);sc.collection.objects.link(cam);d.type='ORTHO';d.clip_start=.001;d.ortho_scale=.66;sc.camera=cam
imgs={}
for v,a in [('front',0),('quarter',45),('profile',90)]:
 t=Vector((0,0,1.285));n=math.radians(a);cam.location=t+Vector((math.sin(n)*3,-math.cos(n)*3,0));cam.rotation_euler=(t-cam.location).to_track_quat('-Z','Y').to_euler();p=out/f'drape-neutral-{v}.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);imgs[p.name]=sha(p)
assert sha(bpy.data.filepath)==source
(out/'actual-drape-visual-receipt.json').write_text(json.dumps({'scope':'actual rejected explicit source-ID welded diagnostic preview, neutral same camera as analytic C, no closure/dynamic/native/visual approval','private_actual_drape_source_sha256':source,'images_sha256':imgs,'source_unchanged':True,'visual_accepted':False},indent=2)+'\n');print('DONE actual rejected drape images',len(imgs))
