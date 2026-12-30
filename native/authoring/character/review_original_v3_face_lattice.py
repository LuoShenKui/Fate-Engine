"""Actual Blender original-v3 editable face lattice source/candidate review.
Hair/cloth hidden deliberately for unobstructed anatomical contour inspection.
Normally requires independent full face contact pass. Explicit rejected-only diagnostic path renders failure evidence, never approval. Not Fate NPR.
"""
import bpy,sys,json,math,hashlib
from pathlib import Path
from mathutils import Vector
args=sys.argv[sys.argv.index('--')+1:];rejected=len(args)==3 and args[2]=='--diagnostic-rejected';assert len(args)==2 or rejected;study,out=map(Path,args[:2])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)
r=json.loads((study/'study-receipt.json').read_text());contact=json.loads((study/'contact-review.json').read_text());blend=study/'editable-lattice.blend';glb=study/'candidate.glb'
need(contact['full_face_gate'] is (not rejected) and contact['candidate_glb_sha256']==r['candidate_glb_sha256']==sha(glb)and r['editable_blend_sha256']==sha(blend)and not r['signed_runtime'],'Exact independent contact-passed input (or explicit rejected-only diagnostic) required')
need(not out.exists()and out.parent.is_dir()and not out.resolve().is_relative_to(study.resolve()),'Choose separate fresh review output')
bpy.ops.wm.open_mainfile(filepath=str(blend),use_scripts=False)
roles=set(r['original_named_face_regions'])|{'Fate_Head_Base_v01','Fate_MouthLine','Fate_NoseInterior','Fate_Neck_Interface_v01','Fate_Ear_L','Fate_Ear_R','Fate_Ear_Fold_L','Fate_Ear_Fold_R'}
for side in ('L','R'):roles|={f'Fate_{p}_{side}'for p in ('Brow','Eye_Surface','UpperLid','LowerLid','EyelidSkin_Upper','EyelidSkin_Lower')}
mods=[];count=r.get('artist_lattice_count',3)
for o in bpy.context.scene.objects:
    if o.type!='MESH':continue
    o.hide_render=o.name not in roles or o.name=='Fate_BaseBody_v01'
    if o.data.shape_keys:
        for k in o.data.shape_keys.key_blocks:k.value=0.
    if o.name in r['original_named_face_regions']:
        m=[q for q in o.modifiers if q.type=='LATTICE'and q.object and q.object.name.startswith('ART_')];need(len(m)==count,'Expected actual artist lattice inventory on '+o.name);mods.extend(m)
need(len(mods)==count*len(r['original_named_face_regions']),'Incomplete original DCC region cage inventory')
sc=bpy.context.scene;sc.render.engine='CYCLES';sc.cycles.device='CPU';sc.cycles.samples=8;sc.cycles.use_denoising=False;sc.render.resolution_x=sc.render.resolution_y=420;sc.render.resolution_percentage=100;sc.render.image_settings.file_format='PNG';sc.render.film_transparent=False
world=bpy.data.worlds.new('Actual anatomy review neutral world');sc.world=world;world.use_nodes=True;world.node_tree.nodes.get('Background').inputs[0].default_value=(.73,.73,.73,1);world.node_tree.nodes.get('Background').inputs[1].default_value=.35
target=Vector((0.,-.01,1.545))
def look(o):o.rotation_euler=(target-o.location).to_track_quat('-Z','Y').to_euler()
for name,loc,power,size in (('Key',(-.6,-.8,2.),12,.75),('Fill',(.6,-.4,1.65),7,.65),('Rim',(0,.6,2.1),6,.65)):
    d=bpy.data.lights.new(name,'AREA');d.energy=power;d.shape='DISK';d.size=size;o=bpy.data.objects.new(name,d);sc.collection.objects.link(o);o.location=loc;look(o)
cd=bpy.data.cameras.new('Actual same-pose anatomy review');cam=bpy.data.objects.new(cd.name,cd);sc.collection.objects.link(cam);sc.camera=cam;cd.type='ORTHO';cd.ortho_scale=.26;sc.view_settings.view_transform='AgX';sc.view_settings.exposure=-.3
out.mkdir();frames=[]
for state,enable in (('original',False),('artist',True)):
    for md in mods:md.show_viewport=md.show_render=enable
    for angle in (0,45,90):
        rad=math.radians(angle);cam.location=target+Vector((.7*math.sin(rad),-.7*math.cos(rad),0));look(cam);bpy.context.view_layer.update();f=out/f'{state}-{angle:02d}.png';sc.render.filepath=str(f);bpy.ops.render.render(write_still=True)
        frames.append({'state':state,'azimuth':angle,'camera_world':[list(row)for row in cam.matrix_world],'file':f.name,'sha256':sha(f)})
need(all(frames[i]['camera_world']==frames[i+3]['camera_world']for i in range(3)), 'Actual DCC camera mismatch')
need(sha(blend)==r['editable_blend_sha256']and sha(glb)==r['candidate_glb_sha256'],'Original source altered')
(out/'review.json').write_text(json.dumps({'schema':1,'kind':'actual_rejected_artist_dcc_face_lattice_diagnostic'if rejected else 'actual_artist_dcc_face_lattice_review','technical_contact_pass':not rejected,'diagnostic_rejected_only':rejected,'source_glb_sha256':r['source_glb_sha256'],'candidate_glb_sha256':r['candidate_glb_sha256'],'editable_blend_sha256':r['editable_blend_sha256'],'contact_receipt_sha256':sha(study/'contact-review.json'),'hair_and_cloth_hidden':True,'neutral_same_pose':True,'renderer':'Blender Cycles CPU diagnostic; not Fate NPR','pixels':[420,420],'frames':frames,'visual_accepted':False,'signed_runtime':False},indent=2)+'\n')
print('Actual source and artist lattice 3+3 unoccluded DCC anatomy '+('REJECTED-ONLY DIAGNOSTIC'if rejected else 'review')+' images, no art acceptance')
