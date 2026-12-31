"""Actual matched same-source neutral clay; no user reference pixels or native art."""
import bpy,sys,json,hashlib,struct
from pathlib import Path
source,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(source);bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);s=bpy.context.scene
body=s.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"]
assert set(x.name for x in s.objects if x.type=="MESH")=={body.name},"Only connected skin prototype mesh intended"
key_name="FATE_ARTIST_PRIMARY_MatureNeutral01"
for k0 in ("FATE_ARTIST_OrbitalAlmond_EnclosedSocket02","FATE_ARTIST_ConnectedFaceStyle01"):body.data.shape_keys.key_blocks[k0].value=1
assert key_name in body.data.shape_keys.key_blocks
for m in body.modifiers:
 if m.type=="SUBSURF":m.levels=1;m.render_levels=1
s.render.engine="BLENDER_WORKBENCH";s.render.resolution_x=s.render.resolution_y=720;s.render.resolution_percentage=100;s.render.image_settings.file_format="PNG";s.render.film_transparent=False
sh=s.display.shading;sh.light="STUDIO";sh.color_type="SINGLE";sh.single_color=(.64,.62,.60);sh.show_cavity=False;sh.show_shadows=True;sh.show_object_outline=False
s.display.render_aa="8"
if s.world is None:s.world=bpy.data.worlds.new("Neutral_Clay")
sh.background_type="WORLD";s.world.color=(.18,.18,.18)
rows=[]
for v in ("front","quarter","profile","rear"):
 cam=s.objects["Fate_Adult_Anatomy_"+v];s.camera=cam
 for variant,weight in (("clinical-skin-only",0.),("mature-primary-skin-only",1.)):
  body.data.shape_keys.key_blocks[key_name].value=weight
  bpy.context.view_layer.update();fn=out/f"{variant}-{v}.png";s.render.filepath=str(fn);bpy.ops.render.render(write_still=True)
  with fn.open("rb")as f:hdr=f.read(24)
  assert hdr[:8]==b"\x89PNG\r\n\x1a\n"and struct.unpack(">II",hdr[16:24])==(720,720)
  rows.append({"variant":variant,"view":v,"weight":weight,"image_sha256":sha(fn),"camera_matrix":[list(r)for r in cam.matrix_world],"ortho_scale":cam.data.ortho_scale,"resolution":[720,720]})
assert sha(source)==before
(out/"receipt.json").write_text(json.dumps({"kind":"actual_mature_primary_skin_only_matched_neutral_diagnostic","source_sha256":before,"actual_key":key_name,"skin_only_clinical_globes_excluded":True,"new_eye_surface_pending":True,"workbench":True,"same_subdivision_level":1,"same_smooth_shading":True,"cavity_disabled":True,"same_camera_per_pair":all(rows[i]["camera_matrix"]==rows[i+1]["camera_matrix"]for i in range(0,len(rows),2)),"actual_frames":rows,"source_unchanged":True,"artist_acceptance":False,"runtime_accepted":False},indent=2))
