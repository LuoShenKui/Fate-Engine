"""Matched actual head and eye close-up render; no art geometry edits."""
import bpy,sys,json,hashlib,struct
from pathlib import Path
from mathutils import Vector
args=sys.argv[sys.argv.index('--')+1:];assert len(args) in (2,3);src,out=map(Path,args[:2]);prior=Path(args[2]) if len(args)==3 else None;out.mkdir(exist_ok=False);sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();before=sha(src);bpy.ops.wm.open_mainfile(filepath=str(src),use_scripts=False);s=bpy.context.scene;body=s.objects['Fate_Artist_CC0_Adult_ConnectedBody_Draft'];eyes=[s.objects['Fate_Artist_CC0_Eye_'+side+'_Draft']for side in ('L','R')];key='FATE_ARTIST_OrbitalAlmond_EnclosedSocket02'
for o in [body]+eyes:o.data.shape_keys.key_blocks[key].value=1.
for m in body.modifiers:
 if m.type=='SUBSURF':m.levels=1;m.render_levels=1
skin,line=body.data.materials[:2];painted=[e.data.materials[0]for e in eyes];sclera=bpy.data.materials.get('Fate_Artist_EyeStudy_ScleraOnly_Compare')
if sclera is None:
 sclera=bpy.data.materials.new('Fate_Artist_EyeStudy_ScleraOnly_Compare');sclera.use_nodes=True;sclera.diffuse_color=(.846,.791,.761,1.);im=bpy.data.images.new('NeutralScleraCompare',width=4,height=4,alpha=True);im.generated_color=(.846,.791,.761,1.);tex=sclera.node_tree.nodes.new('ShaderNodeTexImage');tex.image=im;sclera.node_tree.nodes.active=tex
s.render.engine='BLENDER_WORKBENCH';s.render.resolution_percentage=100;s.render.image_settings.file_format='PNG';s.render.film_transparent=False
sh=s.display.shading;sh.light='STUDIO';sh.color_type='TEXTURE';sh.show_cavity=False;sh.show_shadows=True;sh.show_object_outline=False;s.display.render_aa='8';sh.background_type='WORLD'
if s.world is None:s.world=bpy.data.worlds.new('EyeStudyNeutralWorld')
s.world.color=(.18,.18,.18)
s.view_settings.view_transform='Standard';s.view_settings.look='None';s.view_settings.exposure=0.;s.view_settings.gamma=1.
# Exact camera clone for wider real-eye close shot; no face geometry editing.
front=s.objects['Fate_Adult_Anatomy_front'];close=front.copy();close.data=front.data.copy();s.collection.objects.link(close);close.name='Fate_Artist_EyeClose_Camera';close.data.ortho_scale=.135;close.location.x=0.;close.location.z=1.535
rows=[];prior_rows={}
if prior:
 prior_doc=json.loads(prior.read_bytes());assert prior_doc['kind']=='actual_graph02_eye_pigment_matched_workbench_views' and prior_doc['same_camera_per_pair'] and prior_doc['geometry_same_graph02_endpoint_level1']
 prior_rows={r['view']:r for r in prior_doc['actual_frames'] if r['variant']=='painted-eye'}
 for r in prior_rows.values():assert sha(prior.parent/('painted-eye-'+r['view']+'.png'))==r['image_sha256']
for name,cam,res in [('head-front',front,(720,720)),('head-quarter',s.objects['Fate_Adult_Anatomy_quarter'],(720,720)),('head-profile',s.objects['Fate_Adult_Anatomy_profile'],(720,720)),('eye-close-front',close,(768,512))]:
 s.camera=cam;s.render.resolution_x,s.render.resolution_y=res
 for variant in (('painted-eye',) if prior else ('neutral-sclera','painted-eye')):
  if variant=='neutral-sclera':body.data.materials[1]=skin;[e.data.materials.__setitem__(0,sclera)for e in eyes]
  else:body.data.materials[1]=line;[e.data.materials.__setitem__(0,m)for e,m in zip(eyes,painted)]
  bpy.context.view_layer.update();file=out/(variant+'-'+name+'.png');s.render.filepath=str(file);bpy.ops.render.render(write_still=True)
  h=file.read_bytes()[:24];assert h[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack('>II',h[16:24])==res
  if prior:
   old=prior_rows[name];assert old['camera_matrix']==[list(x)for x in cam.matrix_world] and old['ortho_scale']==cam.data.ortho_scale and old['resolution']==list(res),'Camera mismatch: cannot claim matched V1/V2'
  rows.append({'variant':variant,'view':name,'image_sha256':sha(file),'camera_matrix':[list(x)for x in cam.matrix_world],'ortho_scale':cam.data.ortho_scale,'resolution':list(res)})
assert sha(src)==before;(out/'receipt.json').write_text(json.dumps({'kind':'actual_graph02_eye_pigment_matched_workbench_views','candidate_source_sha256':before,'source_unchanged':True,'same_camera_per_pair':True if prior else all(rows[i]['camera_matrix']==rows[i+1]['camera_matrix']and rows[i]['resolution']==rows[i+1]['resolution']for i in range(0,len(rows),2)), 'matched_prior_receipt_sha256':sha(prior) if prior else None, 'matched_prior_images':{k:v['image_sha256'] for k,v in prior_rows.items()},'geometry_same_graph02_endpoint_level1':True,'actual_frames':rows,'native_signed':False,'visual_accepted':False},indent=2,sort_keys=True)+'\n');print('Actual matched colored eye and upper lid pigment views',len(rows),sha(out/'receipt.json'))
