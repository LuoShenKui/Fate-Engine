"""Actual aligned old/independent blouse candidate neutral and runner views.
Keep private pixel evidence; no visual or native acceptance automatically.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector,Quaternion
args=sys.argv[sys.argv.index('--')+1:];out=Path(args[0]);candidate_only=len(args)>1 and args[1]=='--candidate-only';out.mkdir(parents=True,exist_ok=False);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source=sha(bpy.data.filepath)
sc=next(s for s in bpy.data.scenes if s.get('fate_offline_torso_art_v06'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];old=sc.objects['Fate_OriginalBody_Authoring_v04b_UNAPPROVED'];new=sc.objects['Fate_OriginalBody_ShoulderArt_v06_UNAPPROVED'];shirt=sc.objects['Fate_ArtistOpenBlouse_v06_UNAPPROVED'];action=rig.animation_data.action
app=[o for o in sc.objects if o.type=='MESH'and any(k in o.name for k in ('Tailored_Vest','Original_Collar','Original_Bow'))]
sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=420;sc.render.resolution_y=420;sc.render.resolution_percentage=100;sh=sc.display.shading;sh.light='STUDIO';sh.color_type='SINGLE';sh.single_color=(.62,.60,.58);sh.show_cavity=True;sh.show_shadows=True
orig={o.name:o.hide_render for o in sc.objects if o.type=='MESH'};imgs={}
d=bpy.data.cameras.new('Actual matched blouse shoulder');cam=bpy.data.objects.new('Actual matched blouse shoulder',d);sc.collection.objects.link(cam);d.type='ORTHO';d.clip_start=.001
views={'front':0,'quarter':45,'profile':90}
def visible(o,on):o.hide_render=not on;o.hide_viewport=not on;o.hide_set(not on)
def setup(tag):
 for o in sc.objects:
  if o.type=='MESH':o.hide_render=orig[o.name]
 visible(old,tag=='original');visible(new,tag!='original');visible(shirt,tag=='blouse')
 for o in app:visible(o,tag!='blouse')
 bpy.context.view_layer.update()
def snap(tag,pose,view,theta,full):
 target=Vector((0,0,.85 if full else 1.285));n=math.radians(theta);cam.location=target+Vector((math.sin(n)*3,-math.cos(n)*3,0));cam.rotation_euler=(target-cam.location).to_track_quat('-Z','Y').to_euler();d.ortho_scale=1.80 if full else .66;sc.camera=cam;p=out/f'{tag}-{pose}-{view}.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);imgs[p.name]=sha(p)
for pose in ('neutral','run'):
 if pose=='neutral':
  rig.animation_data.action=None
  for b in rig.pose.bones:b.rotation_mode='QUATERNION';b.rotation_quaternion=Quaternion();b.scale=(1,1,1);b.location=(0,0,0)
 else:rig.animation_data.action=action;sc.frame_set(3)
 bpy.context.view_layer.update()
 for tag in (('blouse',)if candidate_only else ('original','blouse')):
  setup(tag)
  for view,theta in views.items():snap(tag,pose,view,theta,pose=='run')
# Isolate independent body shoulder sculpt from rejected separate blouse;
# old outfit retained; one neutral torso view pair reveal silhouette change.
rig.animation_data.action=None
for b in rig.pose.bones:b.rotation_mode='QUATERNION';b.rotation_quaternion=Quaternion();b.scale=(1,1,1);b.location=(0,0,0)
for tag in (()if candidate_only else ('original','shoulder-only')):
 setup(tag);snap(tag,'neutral','shoulder-only-front',0,False)
assert sha(bpy.data.filepath)==source
(out/'review-receipt.json').write_text(json.dumps({'scope':'actual same-camera original and rejected separate blouse plus independently sculpted shoulder, neutral front/quarter/profile close and selected real fullrun key fullbody; Blender Workbench clay; no native or artistic acceptance','candidate_only_existing_original_pair_reused':candidate_only,'source_private_candidate_sha256':source,'actual_images_sha256':imgs,'source_unchanged':True,'visual_accepted':False},indent=2)+'\n');print('DONE actual matched torso review',len(imgs))
