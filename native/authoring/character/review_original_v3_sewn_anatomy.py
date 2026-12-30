"""Actual same-scene DCC original sleeve vs artist sewn anatomy diagnosis.
No Fate rendering/native binding. Hair and cloth hidden for profile anatomy;
normally requires actual first source gate; explicit failed-only or direct artist rest-only diagnostic modes cannot claim pose/native pass.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector
args=sys.argv[sys.argv.index('--')+1:];rejected=len(args)==4 and args[3]=='--diagnostic-rejected';rest_only=len(args)==4 and args[3]=='--diagnostic-rest-only';assert len(args)==3 or rejected or rest_only;study,pose_receipt,out=map(Path,args[:3])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)
r=json.loads((study/'sewn-study-receipt.json').read_text());q=json.loads(pose_receipt.read_text());blend=study/'artist-sewn-continuous.blend';need(r['kind']=='unsigned_artist_sewn_original_v3_source_study'and not r['native_bound']and not r['signed_runtime']and r['editable_blender_sha256']==sha(blend)==q['editable_blender_sha256'],'Exact actual unsigned artist source required')
if rest_only:need(r.get('direct_artist_sculpt')is True and r['independent_pose_gate']is False and sha(pose_receipt)==sha(study/'sewn-study-receipt.json')and r['artist_sculpt_delta_receipt_sha256']==sha(study/'artist-sculpt-delta.json'),'Explicit unverified direct rest sculpt diagnostic only required')
else:need(q['first_sewn_source_gate']is(not rejected),'Exact first source gate or explicit rejected-only diagnostic required')
need(not out.exists()and out.parent.is_dir()and not out.resolve().is_relative_to(study.resolve()),'Separate fresh source diagnostic output required')
bpy.ops.wm.open_mainfile(filepath=str(blend),use_scripts=False);continuous=bpy.data.objects[r['continuous_node']];originals=[bpy.data.objects['SOURCE_'+x]for x in r['source_role_names'].values()];need(len(originals)==3 and continuous.type=='MESH','Actual original source and sewn mesh owners required')
roles={'Fate_MouthLine','Fate_NoseInterior','Fate_Ear_L','Fate_Ear_R','Fate_Ear_Fold_L','Fate_Ear_Fold_R'}
for side in ('L','R'):roles|={f'Fate_{p}_{side}'for p in ('Brow','Eye_Surface','UpperLid','LowerLid','EyelidSkin_Upper','EyelidSkin_Lower')}
for o in bpy.context.scene.objects:
    if o.type!='MESH':continue
    o.hide_render=o.name not in roles
    if o.data.shape_keys:
        for k in o.data.shape_keys.key_blocks:k.value=0.
for o in originals+[continuous]:o.hide_set(False)
rig=bpy.data.objects['Fate_HeadRig_v01'];need(rig.type=='ARMATURE','Actual original rig missing')
for b in rig.pose.bones:b.rotation_mode='XYZ';b.rotation_euler=(0,0,0)
sc=bpy.context.scene;sc.render.engine='CYCLES';sc.cycles.device='CPU';sc.cycles.samples=8;sc.cycles.use_denoising=False;sc.render.resolution_x=sc.render.resolution_y=420;sc.render.resolution_percentage=100;sc.render.image_settings.file_format='PNG';sc.render.film_transparent=False
world=bpy.data.worlds.new('Actual sewn anatomy review neutral world');sc.world=world;world.use_nodes=True;world.node_tree.nodes.get('Background').inputs[0].default_value=(.73,.73,.73,1);world.node_tree.nodes.get('Background').inputs[1].default_value=.35;target=Vector((0.,-.01,1.545))
def look(o):o.rotation_euler=(target-o.location).to_track_quat('-Z','Y').to_euler()
for name,loc,power,size in (('Key',(-.6,-.8,2.),12,.75),('Fill',(.6,-.4,1.65),7,.65),('Rim',(0,.6,2.1),6,.65)):
    d=bpy.data.lights.new(name,'AREA');d.energy=power;d.shape='DISK';d.size=size;o=bpy.data.objects.new(name,d);sc.collection.objects.link(o);o.location=loc;look(o)
cd=bpy.data.cameras.new('Actual same-pose sewn anatomy review');cam=bpy.data.objects.new(cd.name,cd);sc.collection.objects.link(cam);sc.camera=cam;cd.type='ORTHO';cd.ortho_scale=.26;sc.view_settings.view_transform='AgX';sc.view_settings.exposure=-.3
out.mkdir();frames=[]
for state,sewn in (('original',False),('sewn',True)):
    continuous.hide_render=not sewn
    for o in originals:o.hide_render=sewn
    for angle in (0,45,90):
        rad=math.radians(angle);cam.location=target+Vector((.7*math.sin(rad),-.7*math.cos(rad),0));look(cam);bpy.context.view_layer.update();f=out/f'{state}-{angle:02d}.png';sc.render.filepath=str(f);bpy.ops.render.render(write_still=True);frames.append({'state':state,'azimuth':angle,'camera_world':[list(row)for row in cam.matrix_world],'file':f.name,'sha256':sha(f)})
need(all(frames[i]['camera_world']==frames[i+3]['camera_world']for i in range(3))and sha(blend)==r['editable_blender_sha256'],'Actual DCC camera or source changed')
(out/'review.json').write_text(json.dumps({'schema':1,'kind':'actual_original_sewn_direct_rest_only_diagnostic'if rest_only else('actual_original_sewn_dcc_rejected_diagnostic'if rejected else 'actual_original_sewn_dcc_source_review'),'source_glb_sha256':r['source_glb_sha256'],'editable_blender_sha256':sha(blend),'actual_pose_receipt_sha256':sha(pose_receipt),'first_source_gate':q.get('first_sewn_source_gate',False),'full_source_gate':q.get('full_sewn_source_gate',False),'diagnostic_rejected_only':rejected,'diagnostic_unverified_rest_only':rest_only,'renderer':'Blender Cycles CPU diagnostic; not Fate NPR','hair_cloth_hidden':True,'neutral_same_pose':True,'pixels':[420,420],'frames':frames,'visual_accepted':False,'native_bound':False,'signed_runtime':False},indent=2)+'\n')
print('Actual matched original and sewn 3+3 DCC anatomy '+('UNVERIFIED REST-ONLY DIAGNOSIS'if rest_only else('REJECTED-ONLY DIAGNOSIS'if rejected else 'source review'))+', no native or art approval')
