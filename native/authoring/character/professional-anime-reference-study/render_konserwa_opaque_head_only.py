"""Actual author evaluated head-only reference, source base-color-as-clay
and hair-hidden geometry witness. Never render body's lower or torso mesh.
"""
import bpy,sys,json,hashlib,struct
from pathlib import Path
source,receipt,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(source);r=json.loads(receipt.read_text());assert before==r["private_head_only_source_sha256"]
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);s=bpy.context.scene
objs=[o for o in s.objects if o.type=="MESH"];expected={x["private_head_object"]for x in r["actual_head_objects"]}
assert {o.name for o in objs}==expected and len(objs)==8
# Workbench is neutral lighting, not authored shader reproduction.
# Use actual unlinked Principled base colors for color geometry diagnostic;
# do not invent palette or sample protected/private reference.
mats={}
for o in objs:
 for mat in o.data.materials:
  if mat is None or mat.name in mats:continue
  nodes=[n for n in mat.node_tree.nodes if n.type=="BSDF_PRINCIPLED"]if mat.use_nodes and mat.node_tree else []
  if len(nodes)==1 and not nodes[0].inputs["Base Color"].is_linked:
   color=list(nodes[0].inputs["Base Color"].default_value);a=nodes[0].inputs["Alpha"];mat.diffuse_color=color[:3]+[1.0];mats[mat.name]={"actual_source_principled_unlinked_base_color":color,"actual_source_principled_separate_alpha_linked":a.is_linked,"actual_source_principled_separate_alpha_value":a.default_value,"diagnostic_viewport_alpha_forced_opaque":True}
  else:
   old=list(mat.diffuse_color);mat.diffuse_color=old[:3]+[1.0];mats[mat.name]={"original_viewport_diffuse":old,"diagnostic_viewport_alpha_forced_opaque":True,"note":"source base color linked; no RGB substitution"}
rows=[]
for variant in ("opaque-author-rgb-head","all-geometry-clay"):
 for o in objs:
  o.hide_render=False
 s.display.shading.color_type="MATERIAL"if variant=="opaque-author-rgb-head"else"SINGLE";s.display.shading.single_color=(.64,.62,.60)
 for v in ("front","quarter","profile","rear"):
  cam=s.objects["Konserwa_"+v];s.camera=cam;bpy.context.view_layer.update()
  fn=out/(variant+"-"+v+".png");s.render.filepath=str(fn);bpy.ops.render.render(write_still=True)
  hdr=fn.read_bytes()[:24];assert hdr[:8]==b"\x89PNG\r\n\x1a\n"and struct.unpack(">II",hdr[16:24])==(720,720)
  rows.append({"variant":variant,"view":v,"image_sha256":sha(fn),"camera_matrix":[list(row)for row in cam.matrix_world],"ortho_scale":cam.data.ortho_scale,"actual_visible_meshes":[o.name for o in objs if not o.hide_render]})
assert sha(source)==before
(out/"receipt.json").write_text(json.dumps({"kind":"actual_konserwa_cc0_anime_woman_head_only_workbench_eight_views","source_sha256":before,"source_unchanged":True,"head_only":True,"no_body_images":True,"basecolor_palette_source":mats,"workbench_not_authored_shader":True,"all_geometry_opaque_diagnostic":True,"actual_frames":rows,"reference_only":True,"native_or_art_accepted":False},indent=2))
