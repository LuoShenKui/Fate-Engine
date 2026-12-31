"""True-alpha actual Blender matched baseline/new eyes, no source writes.
Render-only neutral clay skin/area lights, original actual eye pigment
materials including alpha. Distinct Cycles fallback, not native shader.
"""
import bpy,sys,json,hashlib,struct
from pathlib import Path
from mathutils import Vector
old,new,oldr,newr,prior,out=map(Path,sys.argv[sys.argv.index('--')+1:]);out.mkdir(exist_ok=False)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
a=json.loads(oldr.read_text());b=json.loads(newr.read_text());v=json.loads(prior.read_text());old_sha,new_sha=sha(old),sha(new);assert old_sha==a['candidate_sha256']==b['exact_baseline_sha256']==v['candidate_sha256'] and new_sha==b['candidate_sha256']
previous={q['view']:q for q in v['frames']};assert set(previous)=={'front','quarter','profile','close'}
for q in previous.values():assert sha(prior.parent/f"primary02-curved-eye-layer-{q['view']}.png")==q['sha256']
rows=[]
for variant,src,sh in (('old-curved-iris',old,old_sha),('new-mature-iris-line-lash',new,new_sha)):
 bpy.ops.wm.open_mainfile(filepath=str(src.resolve()),use_scripts=False);s=bpy.context.scene;skin=s.objects['Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft']
 for m in skin.modifiers:
  if m.type=='SUBSURF':m.levels=m.render_levels=1
 assert not skin.data.materials
 m=bpy.data.materials.new('TransientMatchedNeutralClay');m.use_nodes=True;bs=next(n for n in m.node_tree.nodes if n.type=='BSDF_PRINCIPLED');bs.inputs['Base Color'].default_value=(.64,.62,.60,1.);bs.inputs['Roughness'].default_value=.90;skin.data.materials.append(m)
 s.render.engine='CYCLES';s.cycles.device='CPU';s.cycles.samples=8;s.cycles.use_denoising=False;s.cycles.max_bounces=4;s.cycles.diffuse_bounces=2;s.cycles.transparent_max_bounces=16
 s.render.threads_mode='FIXED';s.render.threads=1;s.render.resolution_percentage=100;s.render.image_settings.file_format='PNG';s.render.film_transparent=False
 s.view_settings.view_transform='Standard';s.view_settings.look='None';s.view_settings.exposure=-3;s.view_settings.gamma=1
 s.world=bpy.data.worlds.new('TransientMatchedNeutralWorld');s.world.use_nodes=True;s.world.node_tree.nodes.get('Background').inputs['Color'].default_value=(.20,.20,.20,1);s.world.node_tree.nodes.get('Background').inputs['Strength'].default_value=.55
 # Fixed neutral studio lights, identical in both actual sources.
 target=Vector((0,0,1.53))
 for nm,loc,energy,size in (('Key',(-.7,-1.0,2.25),130,1.4),('Fill',(.85,-.6,1.68),65,1.25),('Rim',(.15,.50,2.10),65,.85)):
  d=bpy.data.lights.new('Transient'+nm,'AREA');d.energy=energy;d.shape='DISK';d.size=size;o=bpy.data.objects.new(d.name,d);s.collection.objects.link(o);o.location=loc;o.rotation_euler=(target-o.location).to_track_quat('-Z','Y').to_euler()
 front=s.objects['Fate_Adult_Anatomy_front'];close=front.copy();close.data=front.data.copy();s.collection.objects.link(close);close.name='TransientMatchedClose';close.data.ortho_scale=.135;close.location.x=0;close.location.z=1.530
 for name,cam,res in (('front',front,(640,640)),('quarter',s.objects['Fate_Adult_Anatomy_quarter'],(640,640)),('profile',s.objects['Fate_Adult_Anatomy_profile'],(640,640)),('close',close,(768,512))):
  s.camera=cam;s.render.resolution_x,s.render.resolution_y=res;bpy.context.view_layer.update();q=previous[name];assert q['camera_matrix']==[list(r)for r in cam.matrix_world]and q['ortho_scale']==cam.data.ortho_scale
  path=out/f'{variant}-{name}.png';s.render.filepath=str(path.resolve());bpy.ops.render.render(write_still=True)
  hdr=path.read_bytes()[:24];assert hdr[:8]==b'\x89PNG\r\n\x1a\n'and struct.unpack('>II',hdr[16:24])==res
  rows.append({'variant':variant,'view':name,'frame_sha256':sha(path),'camera_matrix':[list(q)for q in cam.matrix_world],'resolution':list(res),'ortho_scale':cam.data.ortho_scale})
assert sha(old)==old_sha and sha(new)==new_sha
assert all(rows[j]['camera_matrix']==rows[j+4]['camera_matrix']and rows[j]['resolution']==rows[j+4]['resolution']and rows[j]['ortho_scale']==rows[j+4]['ortho_scale']for j in range(4))
(out/'receipt.json').write_text(json.dumps({'kind':'actual-original-eye-layer-matched-true-alpha-diagnostic','baseline_sha256':old_sha,'candidate_sha256':new_sha,'both_sources_unchanged':True,'exact_prior_camera_match_all_four':True,'both_actual_sources_same_camera_and_lights':True,'source_skin_unchanged':True,'renderer':'Blender Cycles CPU 8 samples, denoise unavailable, fixed matched exposure -3 stops, actual source material graphs and alpha; transient same neutral clay skin and lighting, not native Fate/MToon','actual_frames':rows,'art_accepted':False,'native_signed':False},indent=2))
