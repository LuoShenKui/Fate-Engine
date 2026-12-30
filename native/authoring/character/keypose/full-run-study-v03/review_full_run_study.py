"""Actual same-camera original/V2/independent full run Body-v03 review.
No private image export to public repo, no source edit/sign/visual acceptance.
"""
import bpy,sys,json,hashlib,importlib
from pathlib import Path
from mathutils import Vector,Matrix
args=sys.argv[sys.argv.index('--')+1:];base,v2,out=map(Path,args[:3]);narrow=len(args)==4 and args[3]=='--four-poses';out.mkdir(parents=True,exist_ok=False);sha=lambda p:hashlib.sha256(Path(p).read_bytes()).hexdigest();source_sha=sha(bpy.data.filepath)
m=importlib.import_module('bl_ext.fate_local.fate_authoring').motion;sc=next(s for s in bpy.data.scenes if s.get('fate_offline_full_run'));bpy.context.window.scene=sc;rig=sc.objects[sc['fate_keypose_rig']];action=rig.animation_data.action;d,t,c=m.baseline(base.read_bytes());v2t={x['node']:x['rotation_xyzw']for x in json.loads(v2.read_text())['tracks']};r={b.name:(b.parent.matrix_local.inverted()@b.matrix_local).to_quaternion().normalized() if b.parent else m.QID for b in rig.data.bones}
sc.render.engine='BLENDER_WORKBENCH';sc.render.resolution_x=360;sc.render.resolution_y=360;sc.render.resolution_percentage=100;sh=sc.display.shading;sh.light='STUDIO';sh.color_type='SINGLE';sh.single_color=(.62,.60,.58);sh.show_cavity=True;sh.show_shadows=True
cams={v:next(o for o in sc.objects if o.type=='CAMERA' and o.name.startswith('Fate_Keypose_'+v))for v in ('front','profile')};front=cams['front'];rd=front.data.copy();rear=bpy.data.objects.new('Fate_RunStudy_rear',rd);sc.collection.objects.link(rear);rear.location=(front.location.x,-front.location.y,front.location.z);forward=front.rotation_euler.to_matrix()@Vector((0,0,-1));toward=Vector((forward.x,-forward.y,forward.z));rear.rotation_euler=toward.to_track_quat('-Z','Y').to_euler();cams['rear']=rear
frames=[1,3,8,9,13,16]if not narrow else [1,3,8,16];images={}
for tag in ('original','v2','fullrun'):
 for f in frames:
  if tag=='fullrun':rig.animation_data.action=action;sc.frame_set(f)
  else:
   rig.animation_data.action=None;sc.frame_set(f);tracks=t if tag=='original'else v2t
   for b in rig.pose.bones:
    b.rotation_mode='QUATERNION';b.rotation_quaternion=m.original_basis(b.name,f-1,tracks,r);b.location=(0,0,0);b.scale=(1,1,1)
   bpy.context.view_layer.update();root=rig.pose.bones['Fate_Root'];root.matrix=Matrix.Translation(Vector((0,0,-.08)))@root.matrix
  bpy.context.view_layer.update()
  for view,cam in cams.items():
   sc.camera=cam;p=out/f'{tag}-{f:02d}-{view}.png';sc.render.filepath=str(p);bpy.ops.render.render(write_still=True);images[p.name]=sha(p)
assert sha(bpy.data.filepath)==source_sha
(out/'review-receipt.json').write_text(json.dumps({'scope':'actual Blender neutral clay Body-v03 identical cameras front/profile/rear, original/V2 constant old visual compensation and actual independent new editable root curve; no native rendering, performance or art approval','source_editable_study_sha256':source_sha,'original_motion_sha256':sha(base),'v2_motion_sha256':sha(v2),'native_key_frames':frames,'images_sha256':images,'source_unchanged':True,'visual_accepted':False},indent=2)+'\n');print('DONE real gait comparison',len(images))
