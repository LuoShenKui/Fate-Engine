"""Actual skin-only two distinct rest topology studies, matched cameras.
No clinical globes; no new ocular material/hair. Source files untouched.
"""
import bpy,sys,json,hashlib,struct
from pathlib import Path
prior,new,prior_receipt,new_receipt,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
p0,p1=sha(prior),sha(new);r0=json.loads(prior_receipt.read_text());r1=json.loads(new_receipt.read_text());assert p0==r0["candidate_source_sha256"] and p1==r1["candidate_source_sha256"]
rows=[]
for variant,source in (("primary01-scaled-orbit",prior),("primary02-retopo-orbit",new)):
 bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);s=bpy.context.scene;objs=[o for o in s.objects if o.type=="MESH"];assert len(objs)==1
 body=objs[0]
 if variant.startswith("primary01"):
  for name in ("FATE_ARTIST_OrbitalAlmond_EnclosedSocket02","FATE_ARTIST_ConnectedFaceStyle01","FATE_ARTIST_PRIMARY_MatureNeutral01"):body.data.shape_keys.key_blocks[name].value=1
 else:assert body.data.shape_keys is None
 for m in body.modifiers:
  if m.type=="SUBSURF":m.levels=1;m.render_levels=1
 s.render.engine="BLENDER_WORKBENCH";s.render.resolution_x=s.render.resolution_y=720;s.render.resolution_percentage=100;s.render.image_settings.file_format="PNG";s.render.film_transparent=False
 sh=s.display.shading;sh.light="STUDIO";sh.color_type="SINGLE";sh.single_color=(.64,.62,.60);sh.show_cavity=False;sh.show_shadows=True;sh.show_object_outline=False;sh.background_type="WORLD";s.display.render_aa="8"
 if s.world is None:s.world=bpy.data.worlds.new("NeutralClay")
 s.world.color=(.18,.18,.18)
 for v in ("front","quarter","profile","rear"):
  cam=s.objects["Fate_Adult_Anatomy_"+v];s.camera=cam;bpy.context.view_layer.update();fn=out/f"{variant}-{v}.png";s.render.filepath=str(fn);bpy.ops.render.render(write_still=True)
  hdr=fn.read_bytes()[:24];assert hdr[:8]==b"\x89PNG\r\n\x1a\n"and struct.unpack(">II",hdr[16:24])==(720,720)
  rows.append({"variant":variant,"view":v,"image_sha256":sha(fn),"camera_matrix":[list(row)for row in cam.matrix_world],"ortho_scale":cam.data.ortho_scale})
assert sha(prior)==p0 and sha(new)==p1
match=all(rows[i]["camera_matrix"]==rows[i+4]["camera_matrix"]and rows[i]["ortho_scale"]==rows[i+4]["ortho_scale"]for i in range(4));assert match
(out/"receipt.json").write_text(json.dumps({"kind":"actual_primary01_primary02_orbital_skin_matched_topology_comparison","prior_source_sha256":p0,"new_source_sha256":p1,"both_sources_unchanged":True,"same_camera_per_view":match,"same_actual_subdivision_level":1,"skin_only_no_eye_globe_or_new_eye_art":True,"actual_frames":rows,"art_accepted":False,"runtime_accepted":False},indent=2))
