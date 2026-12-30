"""Actual source-only original vs candidate matched hand close inspections.
No generated images, no native render or art acceptance. Use exact private
source and actual geometry-passed candidate, same camera and phase each pair.
"""
import bpy
import hashlib
import json
import math
from pathlib import Path
import sys
from mathutils import Quaternion,Vector
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def need(ok,why):
    if not ok:raise ValueError(why)
def q(r):return Quaternion((r[3],*r[:3])).normalized()
source_p,candidate_p,receipt_p,out=map(Path,sys.argv[sys.argv.index("--")+1:])
need(sha(bpy.data.filepath)=="d1959d3a71f2232fad553767671d5c5c86b4f3b213f366b1ff0c6901052302cf" and
     sha(source_p)=="535913a2d79293f495b63f6fe730b3631fe0c4834591ba2a2de2734d1510b89b" and
     sha(candidate_p)=="d1953dee4c4cf0d43cf3132e661a252fb91ef51c29e40c52b69ca7658c8dc5d8" and
     sha(receipt_p)=="a147d28db046afced91ba29134df149e5d9ffca85d81d3dc2828e8e0c0577478",
     "exact actual source and geometry-passed candidate")
source=json.loads(source_p.read_text());candidate=json.loads(candidate_p.read_text());receipt=json.loads(receipt_p.read_text())
need(candidate["native_admitted"] is False and candidate["visual_accepted"] is False and
     candidate["strict_source_geometry_pass"] is True and receipt["strict_skin_and_garment_pass"] is True and
     receipt["max_protected_actual_pose_matrix_delta"]==receipt["max_actual_rigid_source_sole_marker_delta_m"]==0,
     "source geometry and protected exact gate only")
need(not out.exists(),"new private render directory");out.mkdir(parents=True)
sc=next(s for s in bpy.data.scenes if s.get("fate_offline_wrist_halfgrip_study"));bpy.context.window.scene=sc
rig=sc.objects[sc["fate_keypose_rig"]];body=sc.objects["Fate_OriginalBody_Authoring_v03_UNAPPROVED"]
rig.animation_data.action=None
old=source["new_authored_rotation_keys_xyzw_local"];new=dict(old);new.update(candidate["owned_local_rotations_xyzw"])
def pose(rows,phase):
    x=phase*16.;i=min(int(x),15);u=x-i
    for bone in rig.pose.bones:
        a=q(rows[bone.name][i]);b=q(rows[bone.name][i+1])
        bone.rotation_mode="QUATERNION";bone.rotation_quaternion=a.slerp(b,u)
        bone.location=(0,0,0);bone.scale=(1,1,1)
    roots=source["new_visual_root_translation_keys_xyz_local"]
    rig.pose.bones["Fate_Root"].location=Vector(roots[i]).lerp(Vector(roots[i+1]),u)
    bpy.context.view_layer.update()
sc.render.engine="BLENDER_WORKBENCH";sc.render.resolution_x=480;sc.render.resolution_y=480;sc.render.resolution_percentage=100
sh=sc.display.shading;sh.light="STUDIO";sh.color_type="SINGLE";sh.single_color=(.62,.60,.58);sh.show_cavity=True;sh.show_shadows=True
for o in sc.objects:
    if o.type=="MESH":o.hide_render=o!=body
body.hide_render=False;body.hide_viewport=False;body.hide_set(False)
data=bpy.data.cameras.new("Matched wrist source camera");cam=bpy.data.objects.new("Matched wrist source camera",data)
sc.collection.objects.link(cam);data.type="ORTHO";data.ortho_scale=.245;data.clip_start=.001;sc.camera=cam
images={};cameras={}
# Actual native prior fullrun shown phases and frontmost anatomical sides,
# measured independently from original source pose and matched QA log.
samples=(("frame49",.849999845,"R"),("frame60",.224999711,"L"),("frame105",.34999916,"L"))
for label,phase,side in samples:
    sgn=1 if side=="L" else -1
    pose(old,phase)
    h=rig.pose.bones["Fate_Hand."+side];H=h.matrix.copy()
    target=H@Vector((0,.053,.006))
    wrist=h.head.copy()
    for view,vec in (("palm_threequarter",(-sgn*.50,-.12,.85)),("back_threequarter",(-sgn*.45,-.12,-.88))):
        direction=(H.to_3x3()@Vector(vec)).normalized()
        location=target+direction*.35;rot=(target-location).to_track_quat("-Z","Y").to_euler()
        cam.location=location;cam.rotation_euler=rot
        cameras[label+"_"+view]={"phase":phase,"anatomical_side":side,"ortho_scale":float(data.ortho_scale)}
        for tag,rows in (("original",old),("wrist_halfgrip",new)):
            pose(rows,phase)
            need((rig.pose.bones["Fate_Hand."+side].head-wrist).length<=2e-6,"same wrist head between matched images")
            p=out/f"{label}-{side}-{view}-{tag}.png";sc.render.filepath=str(p)
            bpy.ops.render.render(write_still=True);images[p.name]=sha(p)
need(sha(bpy.data.filepath)=="d1959d3a71f2232fad553767671d5c5c86b4f3b213f366b1ff0c6901052302cf","source study unchanged")
(out/"matched-source-review-receipt.json").write_text(json.dumps({"scope":"actual private Blender neutral-clay matched source geometry hand close at exact prior native shown phases; no native render or art acceptance",
    "source_recipe_sha256":sha(source_p),"candidate_recipe_sha256":sha(candidate_p),"source_geometry_receipt_sha256":sha(receipt_p),
    "matched_source_cameras":cameras,"actual_rendered_images_sha256":images,"native_admitted":False,"visual_accepted":False},indent=2)+"\n")
print("Actual matched private source hand images",len(images))
