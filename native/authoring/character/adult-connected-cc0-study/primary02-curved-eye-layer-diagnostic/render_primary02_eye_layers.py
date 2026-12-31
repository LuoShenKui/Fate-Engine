"""Actual matched diagnostic Workbench texture views; no skin/source writes."""
import bpy,sys,json,hashlib,struct
from pathlib import Path
from mathutils import Vector
src,rec,prior,out=map(Path,sys.argv[sys.argv.index('--')+1:])
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
r=json.loads(rec.read_text());old=json.loads(prior.read_text());before=sha(src);assert r['candidate_sha256']==before and r['eye_layer_geometry_pass'] and old['new_source_sha256']==r['source_sha256'] and old['same_camera_per_view']
prior_rows={q['view']:q for q in old['actual_frames'] if q['variant']=='primary02-retopo-orbit'}
for row in prior_rows.values():assert sha(prior.parent/('primary02-retopo-orbit-'+row['view']+'.png'))==row['image_sha256']
out.mkdir(exist_ok=False);bpy.ops.wm.open_mainfile(filepath=str(src.resolve()),use_scripts=False);s=bpy.context.scene
skin=s.objects['Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft'];assert len([o for o in s.objects if o.type=='MESH'])==5
for m in skin.modifiers:
 if m.type=='SUBSURF':m.levels=1;m.render_levels=1
# Rendering-only clay material matches prior single-color value; saved source
# has unchanged skin material slots and geometry. TEXTURE mode for actual
# original eye maps; this is not an alpha-compositor or native shader proof.
assert not skin.data.materials
m=bpy.data.materials.new('TransientPriorNeutralClay');m.diffuse_color=(.64,.62,.60,1.);skin.data.materials.append(m)
s.render.engine='BLENDER_WORKBENCH';s.render.resolution_percentage=100;s.render.image_settings.file_format='PNG';s.render.film_transparent=False
sh=s.display.shading;sh.light='STUDIO';sh.color_type='TEXTURE';sh.single_color=(.64,.62,.60);sh.show_cavity=False;sh.show_shadows=True;sh.show_object_outline=False;sh.background_type='WORLD';s.display.render_aa='8'
if s.world is None:s.world=bpy.data.worlds.new('NeutralClay')
s.world.color=(.18,.18,.18)
front=s.objects['Fate_Adult_Anatomy_front'];close=front.copy();close.data=front.data.copy();s.collection.objects.link(close);close.name='TransientEyeDetailCamera';close.data.ortho_scale=.135;close.location.x=0;close.location.z=1.530
rows=[]
for name,cam,res in [('front',front,(720,720)),('quarter',s.objects['Fate_Adult_Anatomy_quarter'],(720,720)),('profile',s.objects['Fate_Adult_Anatomy_profile'],(720,720)),('close',close,(768,512))]:
 s.camera=cam;s.render.resolution_x,s.render.resolution_y=res;bpy.context.view_layer.update()
 if name!='close':
  a=prior_rows[name];assert a['camera_matrix']==[list(q)for q in cam.matrix_world] and a['ortho_scale']==cam.data.ortho_scale
 fn=out/f'primary02-curved-eye-layer-{name}.png';s.render.filepath=str(fn.resolve());bpy.ops.render.render(write_still=True)
 hdr=fn.read_bytes()[:24];assert hdr[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack('>II',hdr[16:24])==res
 rows.append({'view':name,'sha256':sha(fn),'camera_matrix':[list(q)for q in cam.matrix_world],'ortho_scale':cam.data.ortho_scale,'resolution':list(res),'prior_skin_only_sha256':prior_rows[name]['image_sha256'] if name!='close'else None})
assert sha(src)==before
(out/'receipt.json').write_text(json.dumps({'kind':'actual_primary02_eye_architecture_workbench_texture_views','candidate_sha256':before,'candidate_unchanged':True,'prior_skin_only_receipt_sha256':sha(prior),'exact_prior_camera_matched_for_front_quarter_profile':True,'skin_only_prior_frames_verified':True,'render_only_skin_clay_same_color_value_different_color_mode':True,'source_skin_unchanged':True,'actual_color_material_texture_views_not_native_alpha_render':True,'frames':rows,'visual_accepted':False},indent=2,sort_keys=True)+'\n')
print('Actual Primary02 eye architecture views',len(rows),sha(out/'receipt.json'))
