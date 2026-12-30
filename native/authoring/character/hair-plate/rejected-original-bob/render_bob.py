import bpy,sys,math,json,hashlib
from pathlib import Path
from mathutils import Vector
source,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)
scene=bpy.context.scene
old=[o for o in scene.objects if o.type=="MESH" and any(k in o.name for k in ("Fate_BackLock_","Fate_SideLock_","Fate_Fringe_"))]
preview=scene.objects.get("REJECTED_Actual_Artist_Plates") or scene.objects.get("Fate_HairPlate_Preview")
assert preview and old
# Diagnose exact actual rejected mesh triangle fold, indexed back to artist plate / longitudinal row.
authored=json.loads((source.parent/"receipt.json").read_text())["roles"]
face_offset=0;folds=[]
for role in authored:
    count=4*(len(role["source"]["knots"])-1)*role["source"]["subdivisions"]
    lowest=1.;min_area=1.;failures=[]
    for i in range(count):
        p=preview.data.polygons[face_offset+i]
        a,b,c,d=[preview.data.vertices[x].co for x in p.vertices]
        n=(b-a).cross(c-a);q=(c-a).cross(d-a)
        dot=n.normalized().dot(q.normalized());area=min(n.length,q.length)*.5
        lowest=min(lowest,dot);min_area=min(min_area,area)
        if n.length<=1e-9 or q.length<=1e-9 or dot<=.25:
            failures.append({"quad":i,"longitudinal_row":i//4,"width_column":i%4,"triangle_normal_dot":dot,"min_triangle_area_m2":area})
    folds.append({"plate":role["name"],"quads":count,"min_normal_dot":lowest,"min_area_m2":min_area,"failures":failures})
    face_offset+=count
assert face_offset==len(preview.data.polygons)
(out/"actual-fold-diagnosis.json").write_text(json.dumps(folds,indent=2))
# Matched neutral clay/color. Preserve original textured shader data and source file.
for mat in bpy.data.materials:
 if mat.name.startswith("Fate_Hair"):mat.diffuse_color=(.135,.070,.065,1)
 if mat.name in ("Fate_Head_Skin","Fate_Neck_Skin","Fate_BaseBody_Neutral"):mat.diffuse_color=(.79,.53,.40,1)
 if mat.name in ("Fate_Eye_Surface",):mat.diffuse_color=(.36,.28,.35,1)
 if mat.name in ("Fate_Eyelid_Ink","Fate_Brow","Fate_Mouth_Ink"):mat.diffuse_color=(.055,.030,.03,1)
# Smooth only original/new hair meshes equally for Workbench, no geometry or normals modified.
scene.render.engine="BLENDER_WORKBENCH";scene.render.resolution_x=520;scene.render.resolution_y=620;scene.render.resolution_percentage=100
scene.render.image_settings.file_format="PNG";scene.render.film_transparent=False
shade=scene.display.shading;shade.light="STUDIO";shade.studiolight_rotate_z=0
shade.color_type="MATERIAL";shade.show_shadows=True;shade.show_cavity=True;shade.cavity_type="WORLD";shade.cavity_ridge_factor=0.7;shade.cavity_valley_factor=0.8
shade.show_object_outline=False;shade.background_type="WORLD"
if scene.world is None:scene.world=bpy.data.worlds.new("Private_Neutral_Background")
scene.world.color=(.23,.23,.23)
scene.display.render_aa="8"
cam=bpy.data.objects.new("Private_Matched_Art_Camera",bpy.data.cameras.new("Private_Matched_Art_Camera"));scene.collection.objects.link(cam);scene.camera=cam;cam.data.type="ORTHO";cam.data.ortho_scale=.40
target=Vector((0,0,1.532))
rc=[]
for label,ang in (("front",0),("quarter",45),("profile",90),("rear",180)):
 theta=math.radians(ang);cam.location=target+Vector((math.sin(theta)*1.7,-math.cos(theta)*1.7,.0));cam.rotation_euler=(target-cam.location).to_track_quat("-Z","Y").to_euler()
 for kind in ("original","plate-draft"):
  for obj in old:obj.hide_render=(kind!="original")
  preview.hide_render=kind!="plate-draft"
  fn=out/f"{kind}-{label}.png";scene.render.filepath=str(fn);bpy.ops.render.render(write_still=True)
  rc.append({"view":label,"variant":kind,"sha256":hashlib.sha256(fn.read_bytes()).hexdigest(),"camera_position":list(cam.location),"ortho_scale":cam.data.ortho_scale})
(out/"render-receipt.json").write_text(json.dumps({"source_sha256":hashlib.sha256(source.read_bytes()).hexdigest(),"kind":"actual_private_blender_workbench_source_diagnosis","frames":rc,"art_accepted":False,"runtime_accepted":False},indent=2))
