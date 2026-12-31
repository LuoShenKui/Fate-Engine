"""Independent cold review of fixed neutral skin-only source and explicit
closed-rim band/station lineage. No strip creation, render, source writes."""
import bpy,sys,json,hashlib
from pathlib import Path
source,receipt,witness,canonical,out=map(Path,sys.argv[sys.argv.index("--")+1:]);sys.path.insert(0,str(canonical))
import fate_artist_eye_ink_attachment as I
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
r=json.loads(receipt.read_text());w=json.loads(witness.read_text());h=sha(source)
I.need(h==r["fixed_source_sha256"]and sha(witness)==r["private_actual_station_witness_sha256"],"Exact fixed neutral source/witness mismatch")
bpy.ops.wm.open_mainfile(filepath=str(source.resolve()),use_scripts=False);s=bpy.context.scene;o=s.objects[w["fixed_object"]]
I.need([q.name for q in s.objects if q.type=="MESH"]==[o.name]and o.get("fate_eyeink_fixed_neutral_draft_only") and not o.get("fate_art_staged"),"Expected isolated neutral fixed skin-only draft")
m=o.data;m.calc_loop_triangles()
attrs={"parent":"ART_OrbitalRetopo_SourceFaceID","child":"ART_EyeInk_EvaluatedChildPolygonID","triangle":"ART_EyeInk_EvaluatedTriangleOrdinal","corner":"ART_EyeInk_EvaluatedSourceLoopID"}
digest=I.canonical({k:[q.value for q in m.attributes[v].data]for k,v in attrs.items()});I.need(digest==r["fixed_source_parent_corner_attrs_sha256"],"Cold source lineage attributes changed")
for n,x in r["fixed_source_uv_corner_copy_exact"].items():
 l=m.uv_layers[n];I.need(I.canonical([list(q.uv)for q in l.data])==x["fixed_loop_rows_sha256"]and bool(l.active_render)==x["render_active"],"Actual fixed UV corner hash/active state changed")
stats={}
for side,v in w["sides"].items():
 b=I.review_band(o,v["fixed_closed_rim_band_witness"]);I.need(I.canonical(b)==r["actual_closed_rim_source_band_witnesses"][side]["exact_band_witness_sha256"],"Actual cold band source witness changed")
 for st in v["actual_station_source_triangles_for_manual_review"]:
  for t in [st["actual_exterior_triangle_for_margin_and_center"],st["actual_adjacent_posterior_triangle"],*st["actual_farther_support_triangle_candidates"]]:
   i=t["fixed_triangle_id"];I.need(list(m.polygons[i].vertices)==t["ordered_fixed_vertices"]and m.attributes[attrs["parent"]].data[i].value==t["source_parent_lineage_id"]and m.attributes[attrs["child"]].data[i].value==t["evaluated_child_polygon"]and [m.attributes[attrs["corner"]].data[k].value for k in m.polygons[i].loop_indices]==t["ordered_actual_source_loop_corners"]and [list(o.matrix_world@m.vertices[v].co)for v in m.polygons[i].vertices]==t["actual_world_vertex_positions"],"Cold actual station parent/corner/world row mismatch")
 stats[side]={"band_review_exact":True,"station_triangle_rows_exact":True,"farther_triangle_selected":False}
I.need(sha(source)==h and not out.exists(),"Cold original source file changed or receipt exists")
out.write_text(json.dumps({"kind":"actual_primary02_fixed_neutral_eyeink_source_cold_review","fixed_source_sha256":h,"private_station_witness_sha256":sha(witness),"actual_source_unchanged":True,"actual_parent_corner_attrs_exact":True,"actual_UV_corner_rows_exact":True,"actual_band_and_station_rows":stats,"artist_line_mesh_authored":False,"native_pose_or_art_accepted":False},indent=2));print("Exact actual fixed neutral skin-only cold review")
