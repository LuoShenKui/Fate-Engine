import bpy,sys,json,hashlib,struct
from pathlib import Path
source,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(source);bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)
s=bpy.context.scene;body=s.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"]
# Keep the clean editable workfile at exact upstream three multires levels.
# For bounded software diagnostic use actual source multires level2 (no shape change).
for m in body.modifiers:
 if m.type=="MULTIRES":m.levels=2;m.render_levels=2
s.render.engine="BLENDER_WORKBENCH";s.render.resolution_x=s.render.resolution_y=720;s.render.resolution_percentage=100;s.render.image_settings.file_format="PNG";s.render.film_transparent=False
sh=s.display.shading;sh.light="STUDIO";sh.color_type="SINGLE";sh.single_color=(.64,.62,.60);sh.show_cavity=True;sh.show_shadows=True;sh.show_object_outline=False
s.display.render_aa="8"
if s.world is None:s.world=bpy.data.worlds.new("Neutral_Clay")
sh.background_type="WORLD";s.world.color=(.18,.18,.18)
rows=[]
for v in ("front","quarter","profile","rear"):
 cam=s.objects["Fate_Adult_Anatomy_"+v];s.camera=cam;fn=out/(v+".png");s.render.filepath=str(fn);bpy.ops.render.render(write_still=True)
 with fn.open("rb")as f:head=f.read(24)
 assert head[:8]==b"\x89PNG\r\n\x1a\n"and struct.unpack(">II",head[16:24])==(720,720)
 rows.append({"view":v,"image_sha256":sha(fn),"camera_matrix":[list(r)for r in cam.matrix_world],"ortho_scale":cam.data.ortho_scale,"resolution":[720,720]})
assert sha(source)==before
(out/"receipt.json").write_text(json.dumps({"kind":"actual_cc0_adult_connected_source_neutral_clay","source_derivative_sha256":before,"workbench":True,"diagnostic_multires_level":2,"upstream_saved_multires_level":3,"all_four_actual_frames":rows,"source_unchanged":True,"art_accepted":False,"runtime_accepted":False},indent=2))
