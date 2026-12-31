"""Actual matched combined FaceStyle01+V2 eyes, primary vs layered pigment.
No source writes, no native or artistic claim.
"""
import bpy,sys,json,hashlib,struct
from pathlib import Path
source,proof,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(source);r=json.loads(proof.read_text());assert before==r["blend_sha256"]
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);s=bpy.context.scene
body=s.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"]
eyes=[s.objects["Fate_Artist_CC0_Eye_"+side+"_Draft"]for side in ("L","R")]
primary=s.objects[r["primary_object"]];layers=[s.objects[n]for n in r["actual_layer_objects"]]
assert all(o.data.materials and o.data.materials[0].use_nodes for o in [body]+eyes)
assert len(body.data.materials)==2 and all(o.data.materials[0].node_tree.nodes.active.type=="TEX_IMAGE" for o in [body]+eyes+layers)
for o in [primary]+layers:
    for mat in o.data.materials:
        tex=mat.node_tree.nodes.active
        assert tex and tex.type=="TEX_IMAGE" and tex.image and tex.image.packed_file
        assert hashlib.sha256(bytes(tex.image.packed_file.data)).hexdigest()==(r["actual_primary_pigment_sha256"]if o==primary else r["actual_layer_pigment_sha256"])
s.render.engine="BLENDER_WORKBENCH";s.render.resolution_x=s.render.resolution_y=720;s.render.resolution_percentage=100
s.render.image_settings.file_format="PNG";s.render.film_transparent=False
sh=s.display.shading;sh.light="STUDIO";sh.color_type="TEXTURE";sh.show_cavity=False;sh.show_shadows=True;sh.show_object_outline=False
s.display.render_aa="8";sh.background_type="WORLD"
if s.world is None:s.world=bpy.data.worlds.new("Bob05NeutralWorld")
s.world.color=(.18,.18,.18);s.view_settings.view_transform="Standard";s.view_settings.look="None";s.view_settings.exposure=0.;s.view_settings.gamma=1.
primary.hide_render=False;rows=[]
for name in ("front","quarter","profile","rear"):
    cam=s.objects["Fate_Adult_Anatomy_"+name];s.camera=cam
    for variant,visible in (("primary-only",False),("layered",True)):
        for o in layers:o.hide_render=not visible
        bpy.context.view_layer.update();fn=out/f"{variant}-{name}.png";s.render.filepath=str(fn);bpy.ops.render.render(write_still=True)
        with fn.open("rb")as f:h=f.read(24)
        assert h[:8]==b"\x89PNG\r\n\x1a\n"and struct.unpack(">II",h[16:24])==(720,720)
        rows.append({"view":name,"variant":variant,"layers_visible":visible,"image_sha256":sha(fn),
                     "camera_matrix":[list(x)for x in cam.matrix_world],"ortho_scale":cam.data.ortho_scale})
assert all(rows[i]["camera_matrix"]==rows[i+1]["camera_matrix"]and rows[i]["ortho_scale"]==rows[i+1]["ortho_scale"]for i in range(0,len(rows),2))
assert sha(source)==before
(out/"receipt.json").write_text(json.dumps({"kind":"actual_combined_face_eye_primary_vs_layered_artist_hair",
    "source_sha256":before,"strict_source_gate_pass":r["strict_source_gate_pass"],"same_camera":True,"same_pose":True,
    "actual_workbench_texture_mode":"TEXTURE","actual_hair_packed_texture_sha256":[r["actual_primary_pigment_sha256"],r["actual_layer_pigment_sha256"]],
    "actual_skin_eye_materials":[[m.name for m in o.data.materials]for o in [body]+eyes],
    "source_unchanged":True,"actual_frames":rows,"art_accepted":False,"runtime_accepted":False},indent=2)+"\n")
