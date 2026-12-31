"""Actual original clothed Shino VRM, head-only physical camera crop.
No apparel or mesh/material hiding/modification. Blender glTF unlit fallback
uses embedded source textures; not Unity/VRoid MToon or Fate engine output.
No whole-body render, no saved .blend, source immutable.
"""
import bpy,sys,json,hashlib,struct,math
from pathlib import Path
from mathutils import Vector
source,metadata,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(source);r=json.loads(metadata.read_text());assert before==r["source_sha256"]=="1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"
raw=source.read_bytes();n=struct.unpack_from("<I",raw,12)[0];g=json.loads(raw[20:20+n]);assert g["extensions"]["VRM"]["meta"]["licenseName"]=="CC0"
bpy.ops.wm.read_factory_settings(use_empty=True);bpy.ops.import_scene.gltf(filepath=str(source),merge_vertices=False);s=bpy.context.scene
orig_names={n.get("name")for n in g["nodes"]if "mesh"in n};objs=[o for o in s.objects if o.type=="MESH"and o.name in orig_names];assert {o.name for o in objs}=={"Face","Body","Hair001"}
for o in s.objects:
 if o.type=="ARMATURE":o.data.pose_position="REST"
for o in objs:
 if o.data.shape_keys:
  for k in o.data.shape_keys.key_blocks[1:]:k.value=0
# No authored mesh or material is hidden. Only exclude importer-generated
# armature display helpers, which are not original glTF mesh nodes.
helpers=[o for o in s.objects if o.type=="MESH"and o.name not in orig_names]
for o in helpers:o.hide_render=True
assert all(not o.hide_render for o in objs)
s.render.engine="CYCLES"
s.cycles.device="CPU";s.cycles.samples=4;s.cycles.use_denoising=False;s.cycles.max_bounces=4;s.cycles.transparent_max_bounces=16
s.render.threads_mode="FIXED";s.render.threads=1
s.render.resolution_x=s.render.resolution_y=720;s.render.resolution_percentage=100;s.render.image_settings.file_format="PNG";s.render.film_transparent=False
s.view_settings.view_transform="Standard";s.view_settings.look="None";s.view_settings.exposure=0.;s.view_settings.gamma=1.
s.world=bpy.data.worlds.new("NeutralHeadCropBackground");s.world.use_nodes=True;s.world.node_tree.nodes.get("Background").inputs["Color"].default_value=(.18,.18,.18,1)
# Camera crop contains only head, upper hair and clothed collar/shoulder
# region. Original rest model stays entirely intact. Face geometry
# positive Y forward. Camera vertical range1.315...1.675m.
target=Vector((0.0003,.02,1.495));scale=.36
rows=[]
for label,az in (("front",0),("quarter",45),("profile",90)):
 a=math.radians(az);d=bpy.data.cameras.new("Shino_HeadCrop_"+label);o=bpy.data.objects.new(d.name,d);s.collection.objects.link(o);o.location=target+Vector((math.sin(a),math.cos(a),0))*1.3;o.rotation_euler=(target-o.location).to_track_quat("-Z","Y").to_euler();d.type="ORTHO";d.ortho_scale=scale;d.clip_start=.03;d.clip_end=8;s.camera=o;bpy.context.view_layer.update()
 fn=out/(label+".png");s.render.filepath=str(fn);bpy.ops.render.render(write_still=True)
 hdr=fn.read_bytes()[:24];assert hdr[:8]==b"\x89PNG\r\n\x1a\n"and struct.unpack(">II",hdr[16:24])==(720,720)
 rows.append({"view":label,"image_sha256":sha(fn),"camera_matrix":[list(r)for r in o.matrix_world],"ortho_scale":scale,"vertical_crop_world_z":[target.z-scale/2,target.z+scale/2]})
assert sha(source)==before and all(not o.hide_render for o in objs)
(out/"receipt.json").write_text(json.dumps({"kind":"actual_original_shino_clothed_gltf_unlit_head_crop","source_sha256":before,"source_unchanged":True,"original_meshes_all_visible":[o.name for o in objs],"importer_helper_meshes_excluded":[o.name for o in helpers],"original_clothing_materials_untouched":True,"whole_body_rendered":False,"head_crop_only":True,"renderer":"Blender CPU Cycles imported glTF KHR_materials_unlit fallback, 4 samples, original texture/alpha, not VRoid MToon or Fate","actual_frames":rows,"reference_only":True,"art_or_runtime_accepted":False},indent=2))
