"""Actual matched same-source neutral clay; no user reference pixels or native art."""
import bpy,sys,json,hashlib,struct
from pathlib import Path
source,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(source);bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);s=bpy.context.scene
objects=[s.objects[n]for n in ("Fate_Artist_CC0_Adult_ConnectedBody_Draft","Fate_Artist_CC0_Eye_L_Draft","Fate_Artist_CC0_Eye_R_Draft")];body=objects[0]
key_name="FATE_ARTIST_EXPR_SubtleSmile01"
for o in objects:o.data.shape_keys.key_blocks["FATE_ARTIST_OrbitalAlmond_EnclosedSocket02"].value=1
body.data.shape_keys.key_blocks["FATE_ARTIST_ConnectedFaceStyle01"].value=1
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
 for variant,weight in (("identity-neutral",0.),("subtle-smile",1.)):
  body.data.shape_keys.key_blocks[key_name].value=weight
  bpy.context.view_layer.update();fn=out/f"{variant}-{v}.png";s.render.filepath=str(fn);bpy.ops.render.render(write_still=True)
  with fn.open("rb")as f:hdr=f.read(24)
  assert hdr[:8]==b"\x89PNG\r\n\x1a\n"and struct.unpack(">II",hdr[16:24])==(720,720)
  rows.append({"variant":variant,"view":v,"weight":weight,"image_sha256":sha(fn),"camera_matrix":[list(r)for r in cam.matrix_world],"ortho_scale":cam.data.ortho_scale,"resolution":[720,720]})
assert sha(source)==before
(out/"receipt.json").write_text(json.dumps({"kind":"actual_connected_subtle_smile_matched_expression_diagnostic","source_sha256":before,"actual_key":key_name,"workbench":True,"same_subdivision_level":1,"same_smooth_shading":True,"cavity_disabled":True,"same_camera_per_pair":all(rows[i]["camera_matrix"]==rows[i+1]["camera_matrix"]for i in range(0,len(rows),2)),"actual_frames":rows,"source_unchanged":True,"artist_acceptance":False,"runtime_accepted":False},indent=2))
