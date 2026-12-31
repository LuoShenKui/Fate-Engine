"""One explicitly rejected real anchored EyeInk neutral visual diagnostic.
Exact prior actual baseline frames reused byte-identically (same Cycles
settings), new actual four views; compose original old source layers only
in transient render scene. No source/geometry/paint writes, no art/native
acceptance, old raw cage contact failure retained."""
import bpy,sys,json,hashlib,struct,shutil
from pathlib import Path
from mathutils import Vector
old,new,oldreceipt,newreceipt,prior,prior_script,out=map(Path,sys.argv[sys.argv.index("--")+1:])
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
canon=lambda x:hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
OLD="ccc0f79ee19507b04e8d8e15ddf59a32cce99e9ff0cbb5f170d9c72ee6289da7"
NEW="51fe18d801175159d0287b05a02a6c47415c41b5dac44f64e199d157f10d69f7"
PRIOR="567f56b2c2551895f547f4cc81fc6da040b3f1b7082bbf803d38f1b8e4f4e26d"
SCRIPT="dff691177f34de379dfbbad03e8c1faf24c95bfa0efcb3861d3c40cf6751ff32"
A=json.loads(oldreceipt.read_text());B=json.loads(newreceipt.read_text());P=json.loads(prior.read_text())
assert (sha(old),sha(new),sha(prior),sha(prior_script))==(OLD,NEW,PRIOR,SCRIPT)
assert A["candidate_sha256"]==P["baseline_sha256"]==B["exact_old_eye_source_sha256"]==OLD and B["candidate_source_sha256"]==NEW and not B["actual_neutral_source_contact_pass"]
assert B["actual_anchored_strip_source_sides"]["L"]["independent_actual_raw_original_and_old_eye_geometry_contacts"]["immutable_original_raw_skin"]=={"actual_artist_raw_BVH_pairs":26,"actual_rebuilt_preview_BVH_pairs":26}
assert B["actual_anchored_strip_source_sides"]["R"]["independent_actual_raw_original_and_old_eye_geometry_contacts"]["immutable_original_raw_skin"]=={"actual_artist_raw_BVH_pairs":47,"actual_rebuilt_preview_BVH_pairs":47}
assert P["both_actual_sources_same_camera_and_lights"]and P["both_sources_unchanged"]and "exposure -3" in P["renderer"]
previous={q["view"]:q for q in P["actual_frames"]if q["variant"]=="old-curved-iris"};assert set(previous)=={"front","quarter","profile","close"}
for k,q in previous.items():assert sha(prior.parent/f"old-curved-iris-{k}.png")==q["frame_sha256"]
out.mkdir(exist_ok=False)
# Read exact previous source for independent eye geometry/material and
# actual neutral S1 vertex/triangle equivalence; reuse previous actual
# baseline frames unchanged rather than rerender same source.
names=["Fate_Primary02_CurvedSclera_L","Fate_Primary02_CurvedIrisMask_L","Fate_Primary02_CurvedSclera_R","Fate_Primary02_CurvedIrisMask_R"]
def image_node_material(m):
 q=m.node_tree;images=[]
 for n in q.nodes:
  if n.type=="TEX_IMAGE":
   assert n.image and n.image.packed_file
   images.append({"name":n.image.name,"packed_sha256":hashlib.sha256(bytes(n.image.packed_file.data)).hexdigest(),"colorspace":n.image.colorspace_settings.name,"size":list(n.image.size),"interpolation":n.interpolation,"extension":n.extension})
 bs=next(n for n in q.nodes if n.type=="BSDF_PRINCIPLED")
 def link(k):
  v=bs.inputs[k]
  if v.is_linked:return [[x.from_node.type,x.from_socket.name,x.from_node.image.name if x.from_node.type=="TEX_IMAGE"else None]for x in v.links]
  x=v.default_value;return list(x)if hasattr(x,"__iter__")else float(x)
 return {"images":images,"surface_render_method":m.surface_render_method,"base":link("Base Color"),"alpha":link("Alpha"),"roughness":link("Roughness"),"specular":link("Specular IOR Level")}
def eye_digest(o):
 m=o.data;m.calc_loop_triangles();return {"world_points_sha256":canon([list(o.matrix_world@v.co)for v in m.vertices]),"actual_triangles_sha256":canon([list(t.vertices)for t in m.loop_triangles]),"UV_loop_rows_sha256":canon({u.name:[list(q.uv)for q in u.data]for u in m.uv_layers}),"actual_material_source":image_node_material(m.materials[0])}
def skin_rows(obj,m):
 m.calc_loop_triangles();return {"world_points_sha256":canon([list(obj.matrix_world@v.co)for v in m.vertices]),"ordered_actual_triangle_vertices_sha256":canon([list(t.vertices)for t in m.loop_triangles]),"vertex_count":len(m.vertices),"triangle_count":len(m.loop_triangles)}
def pre_lights(scene):return [{ "name":o.name,"matrix":[list(r)for r in o.matrix_world],"type":o.data.type,"energy":o.data.energy,"color":list(o.data.color)}for o in scene.objects if o.type=="LIGHT"]
bpy.ops.wm.open_mainfile(filepath=str(old.resolve()),use_scripts=False);s=bpy.context.scene
oldskin=s.objects["Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft"]
for m in oldskin.modifiers:
 if m.type=="SUBSURF":m.levels=m.render_levels=1
bpy.context.view_layer.update();dep=bpy.context.evaluated_depsgraph_get();ev=oldskin.evaluated_get(dep);me=ev.to_mesh()
try:old_skin_rows=skin_rows(ev,me)
finally:ev.to_mesh_clear()
old_eye_rows={n:eye_digest(s.objects[n])for n in names};old_lights=pre_lights(s)
assert old_skin_rows["vertex_count"]==41764 and old_skin_rows["triangle_count"]==83524
rows=[]
for name,q in previous.items():
 src=prior.parent/f"old-curved-iris-{name}.png";dst=out/f"old-curved-iris-{name}.png";shutil.copyfile(src,dst);assert sha(dst)==q["frame_sha256"];rows.append({**q,"actual_previous_baseline_reused_byte_exact":True})
# Compose only in this transient render scene, never save either source.
bpy.ops.wm.open_mainfile(filepath=str(new.resolve()),use_scripts=False);s=bpy.context.scene;skin=s.objects["Fate_Primary02_S1_FixedEyeInkOwner_DRAFT"]
assert not skin.modifiers and not skin.data.materials and skin_rows(skin,skin.data)==old_skin_rows and pre_lights(s)==old_lights
with bpy.data.libraries.load(str(old.resolve()),link=False)as(q,dst):
 assert all(n in q.objects for n in names);dst.objects=names.copy()
eyes=list(dst.objects);assert len(eyes)==4 and all(eyes)
c=bpy.data.collections.new("Transient exact original eye material sources");s.collection.children.link(c)
for o in eyes:c.objects.link(o)
bpy.context.view_layer.update()
new_eye_rows={n:eye_digest(o)for n,o in zip(names,eyes)};assert new_eye_rows==old_eye_rows
# Exact existing new anchored strip source ink, never repaint.
inks=[s.objects["Fate_ActualS1_AnchoredEyeInk_DRAFT_"+side]for side in ("L","R")]
ink_meta={side:eye_digest(o)for side,o in zip(("L","R"),inks)}
for side,q in ink_meta.items():
 assert q["actual_material_source"]["images"][0]["packed_sha256"]==B["actual_anchored_strip_source_sides"][side]["material_source"]["original_packed_rgba_sha256"]
assert len([o for o in s.objects if o.type=="MESH"])==7
m=bpy.data.materials.new("TransientMatchedNeutralClay");m.use_nodes=True;bs=next(n for n in m.node_tree.nodes if n.type=="BSDF_PRINCIPLED");bs.inputs["Base Color"].default_value=(.64,.62,.60,1.);bs.inputs["Roughness"].default_value=.90;skin.data.materials.append(m)
s.render.engine="CYCLES";s.cycles.device="CPU";s.cycles.samples=8;s.cycles.use_denoising=False;s.cycles.max_bounces=4;s.cycles.diffuse_bounces=2;s.cycles.transparent_max_bounces=16
s.render.threads_mode="FIXED";s.render.threads=1;s.render.resolution_percentage=100;s.render.image_settings.file_format="PNG";s.render.film_transparent=False
s.view_settings.view_transform="Standard";s.view_settings.look="None";s.view_settings.exposure=-3;s.view_settings.gamma=1
s.world=bpy.data.worlds.new("TransientMatchedNeutralWorld");s.world.use_nodes=True;s.world.node_tree.nodes.get("Background").inputs["Color"].default_value=(.20,.20,.20,1);s.world.node_tree.nodes.get("Background").inputs["Strength"].default_value=.55
target=Vector((0,0,1.53))
for nm,loc,energy,size in (("Key",(-.7,-1.0,2.25),130,1.4),("Fill",(.85,-.6,1.68),65,1.25),("Rim",(.15,.50,2.10),65,.85)):
 d=bpy.data.lights.new("Transient"+nm,"AREA");d.energy=energy;d.shape="DISK";d.size=size;o=bpy.data.objects.new(d.name,d);s.collection.objects.link(o);o.location=loc;o.rotation_euler=(target-o.location).to_track_quat("-Z","Y").to_euler()
front=s.objects["Fate_Adult_Anatomy_front"];close=front.copy();close.data=front.data.copy();s.collection.objects.link(close);close.name="TransientMatchedClose";close.data.ortho_scale=.135;close.location.x=0;close.location.z=1.530
for name,cam,res in (("front",front,(640,640)),("quarter",s.objects["Fate_Adult_Anatomy_quarter"],(640,640)),("profile",s.objects["Fate_Adult_Anatomy_profile"],(640,640)),("close",close,(768,512))):
 s.camera=cam;s.render.resolution_x,s.render.resolution_y=res;bpy.context.view_layer.update();q=previous[name];assert q["camera_matrix"]==[list(r)for r in cam.matrix_world]and q["ortho_scale"]==cam.data.ortho_scale and q["resolution"]==list(res)
 path=out/f"new-explicit-anchored-line-{name}.png";s.render.filepath=str(path.resolve());bpy.ops.render.render(write_still=True)
 hdr=path.read_bytes()[:24];assert hdr[:8]==b"\x89PNG\r\n\x1a\n"and struct.unpack(">II",hdr[16:24])==res
 rows.append({"variant":"new-explicit-anchored-line","view":name,"frame_sha256":sha(path),"camera_matrix":[list(r)for r in cam.matrix_world],"resolution":list(res),"ortho_scale":cam.data.ortho_scale,"actual_previous_baseline_reused_byte_exact":False})
assert sha(old)==OLD and sha(new)==NEW and new_eye_rows=={n:eye_digest(o)for n,o in zip(names,eyes)} and ink_meta=={side:eye_digest(o)for side,o in zip(("L","R"),inks)}
doc={"kind":"actual_matched_rejected_Primary02_anchored_eyeink_visual_diagnostic","exact_old_baseline_sha256":OLD,"exact_rejected_anchored_candidate_sha256":NEW,"exact_previous_baseline_actual_receipt_sha256":PRIOR,"previous_render_script_sha256":SCRIPT,"prior_four_actual_baseline_frames_reused_exactly":True,"new_four_candidate_frames_actually_rendered":True,"same_actual_S1_positions_and_ordered_triangles":True,"actual_S1_skin_geometry_witness":old_skin_rows,"same_exact_existing_old_curved_eye_geometry_UV_packed_textures_and_alpha":True,"actual_old_eye_sources":old_eye_rows,"actual_anchored_line_material_metadata_unchanged":ink_meta,"same_camera_resolution_lights_exposure_for_each_pair":True,"renderer":"Blender CPU Cycles8 samples, no denoise, exposure -3, same prior neutral clay studio lighting; actual material graph and alpha, not native Fate","fixed_S1_strip_dual_contact_pass":True,"immutable_original_raw_skin_L_R_strip_BVH_pairs":[26,47],"combined_neutral_source_geometry_pass":False,"art_accepted":False,"native_signed":False,"source_input_files_unchanged":True,"actual_frames":rows}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print("Actual one rejected matched anchored line diagnostic",sha(out/"receipt.json"))
