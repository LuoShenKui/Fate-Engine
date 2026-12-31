"""Actual 4-angle matched Blender Workbench draft review. No user reference pixels."""
import bpy,sys,json,hashlib,struct
from pathlib import Path
source,proof,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(source);r=json.loads(proof.read_text());assert before==r["blend_sha256"]
# Original face/neck source remains unchanged, only visibility in private draft.
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);s=bpy.context.scene
body=s.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"]
eyes=[s.objects["Fate_Artist_CC0_Eye_"+side+"_Draft"]for side in ("L","R")]
hair=s.objects[r.get("preview_object","Artist_Bob_V01_Draft")];proxy=s.objects.get("Actual_Neutral_Upper_Body_Clearance_Witness")
assert (proxy is None or proxy.hide_render) and all(o.data.shape_keys.key_blocks[r["existing_orbital_key"]].value==r["review_weight"]for o in [body]+eyes)
for o in [body]+eyes:o.color=(.64,.62,.60,1.)
# Workbench object-color separation makes actual geometry visible; it is not
# a signed production pigment or NPR render. Matched cameras preserved.
hair.color=(.155,.098,.074,1.)
s.render.engine="BLENDER_WORKBENCH";s.render.resolution_x=s.render.resolution_y=720;s.render.resolution_percentage=100
s.render.image_settings.file_format="PNG";s.render.film_transparent=False
sh=s.display.shading;sh.light="STUDIO";sh.color_type="OBJECT";sh.show_cavity=False;sh.show_shadows=True;sh.show_object_outline=False
s.display.render_aa="8"
if s.world is None:s.world=bpy.data.worlds.new("Neutral_Clay")
sh.background_type="WORLD";s.world.color=(.18,.18,.18)
rows=[]
for name in ("front","quarter","profile","rear"):
    cam=s.objects["Fate_Adult_Anatomy_"+name];s.camera=cam
    for variant,visible in (("bare",False),("hair-separated",True)):
        hair.hide_render=not visible
        bpy.context.view_layer.update();fn=out/f"{variant}-{name}.png";s.render.filepath=str(fn);bpy.ops.render.render(write_still=True)
        with fn.open("rb")as f:hdr=f.read(24)
        assert hdr[:8]==b"\x89PNG\r\n\x1a\n"and struct.unpack(">II",hdr[16:24])==(720,720)
        rows.append({"view":name,"variant":variant,"hair_visible":visible,"image_sha256":sha(fn),
                     "camera_matrix":[list(x)for x in cam.matrix_world],"ortho_scale":cam.data.ortho_scale})
assert all(rows[i]["camera_matrix"]==rows[i+1]["camera_matrix"] and rows[i]["ortho_scale"]==rows[i+1]["ortho_scale"]for i in range(0,len(rows),2))
assert sha(source)==before
(out/"receipt.json").write_text(json.dumps({"kind":"actual_separate_artist_bob_matched_neutral_draft",
    "source_sha256":before,"strict_source_gate_pass":r["strict_source_gate_pass"],"same_camera":True,
    "actual_workbench_color_separation":True,"same_pose":True,"source_unchanged":True,
    "actual_frames":rows,"art_accepted":False,"runtime_accepted":False},indent=2)+"\n")
