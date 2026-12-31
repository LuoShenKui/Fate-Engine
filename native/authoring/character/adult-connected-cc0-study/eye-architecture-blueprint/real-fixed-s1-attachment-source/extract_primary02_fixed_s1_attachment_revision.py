"""Actual source-only immutable Primary02 S1 fixed triangle diagnostic.
No artist line, pigment, eye layer, auto face generation, rendering, rig,
dynamic topology correlation or source/product adoption. Extracts exact
actual evaluated neutral loops/UV and parent-edge ownership. Requires
pinned private source metadata; never modifies original source files.
"""
import bpy,sys,json,hashlib
from pathlib import Path
from collections import Counter,defaultdict
from mathutils import Vector
from mathutils.bvhtree import BVHTree
src,old_receipt,plan,canonical_dir,out=map(Path,sys.argv[sys.argv.index("--")+1:])
sys.path.insert(0,str(canonical_dir))
import fate_artist_eye_ink_attachment as I
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
need=I.need;canon=I.canonical;edge=I.edge
EXPECTED="19412a00e16089b66693aabe66a16edcccc43464d617102c262014600b9bf206"
PLAN="d12a3c70e7cf2e31d815f8298464e4eb2f4b559b43985f0b21988a6eb3d86c4c"
MODULE="a9bed648975a4e7926336d21328bf1983da7a1474c7e930cf794cf058256b84c"
need(sha(src)==EXPECTED and sha(plan)==PLAN and sha(canonical_dir/"fate_artist_eye_ink_attachment.py")==MODULE,"Exact source/plan/hardened module required")
A=json.loads(old_receipt.read_text());P=json.loads(plan.read_text());need(A["candidate_source_sha256"]==P["skin_source_sha256"]==EXPECTED and sha(old_receipt)==P["actual_source_receipt_sha256"],"Exact actual source receipt mismatch")
out.mkdir(exist_ok=False)
bpy.ops.wm.open_mainfile(filepath=str(src.resolve()),use_scripts=False);scene=bpy.context.scene
old=scene.objects["Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft"]
need([x.name for x in scene.objects if x.type=="MESH"]==[old.name]and old.data.shape_keys is None and old.parent is None and old.animation_data is None,"Expected exact skin-only neutral source")
ATTR="ART_OrbitalRetopo_SourceFaceID"
def frows(x):return [list(float(y)for y in v)for v in x]
def lineage(m):
 a=m.attributes.get(ATTR);need(a and a.domain=="FACE"and a.data_type=="INT"and len(a.data)==len(m.polygons),"Actual source-owned FACE lineage missing")
 rows=[int(q.value)for q in a.data];need(all(q>0 for q in rows),"Invalid source parent lineage ID");return rows
def read_mesh(m):
 m.calc_loop_triangles();U={l.name:{"render":bool(l.active_render),"rows":frows(q.uv for q in l.data)}for l in m.uv_layers};V=frows(v.co for v in m.vertices);F=[list(p.vertices)for p in m.polygons];L=lineage(m);T=[{"polygon":int(q.polygon_index),"vertices":list(q.vertices),"loops":list(q.loops),"parent_lineage":L[q.polygon_index]}for q in m.loop_triangles]
 M=[x.name if x else None for x in m.materials];MI=[p.material_index for p in m.polygons];smooth=[bool(p.use_smooth)for p in m.polygons]
 return {"vertices":V,"faces":F,"triangles":T,"lineage":L,"uv":U,"active_uv":m.uv_layers.active.name if m.uv_layers.active else None,"materials":M,"material_indices":MI,"smooth_flags":smooth,"has_custom_normals":bool(m.has_custom_normals)}
def raw_state(obj):
 return canon({"mesh":read_mesh(obj.data),"world":frows(obj.matrix_world),"mods":[[m.name,m.type,m.levels,m.render_levels,m.subdivision_type]for m in obj.modifiers],"groups":[g.name for g in obj.vertex_groups],"weights":[[(g.group,float(g.weight))for g in v.groups]for v in obj.data.vertices]})
def geometry(rows,world):
 V=[world@Vector(v)for v in rows["vertices"]];T=[tuple(t["vertices"])for t in rows["triangles"]];B=BVHTree.FromPolygons(V,T,all_triangles=True);pairs=sum(1 for i,j in B.overlap(B)if i<j and not set(T[i])&set(T[j]));areas=[(V[b]-V[a]).cross(V[c]-V[a]).length*.5 for a,b,c in T]
 return {"actual_vertices":len(V),"actual_loop_triangles":len(T),"actual_nonadjacent_bvh_pairs":pairs,"actual_min_triangle_area_m2":min(areas),"actual_degenerate_triangles":sum(x<=1e-12 for x in areas),"raw_geometry_contact_pass":pairs==0 and min(areas)>1e-12,"actual_world_vertex_rows_sha256":canon(frows(V)),"actual_loop_triangle_rows_sha256":canon(rows["triangles"])}
def owners(faces):
 e=defaultdict(list)
 for j,f in enumerate(faces):
  for x,y in zip(f,f[1:]+f[:1]):e[edge(x,y)].append((j,x,y))
 need(all(len(q)==2 and(q[0][1],q[0][2])==(q[1][2],q[1][1])for q in e.values()),"Evaluated/raw source not closed directed manifold edge topology")
 return e
raw=read_mesh(old.data);raw_before=raw_state(old);world=old.matrix_world.copy();need((len(raw["vertices"]),len(raw["faces"]),len(raw["triangles"]))==(10412,10471,20820),"Exact actual raw source counts mismatch")
r_owners=owners(raw["faces"]);need(len(set(raw["lineage"]))==len(raw["lineage"]),"Raw lineage IDs must uniquely identify actual source polygons")
for side,b in P["side_plans"].items():
 lo,hi=b["source_exterior_raw_polygon_range"];F={j:raw["faces"][j]for j in range(lo,hi+1)}
 need(canon(F)==b["actual_exterior_face_ordered_vertex_digest"]and raw["lineage"][lo:hi+1]==b["actual_parent_face_lineage_ids"],"Actual raw exterior polygon/source lineage changed")
 for k in ("raw_rim_edge_parent_owner_witness","raw_outer_edge_parent_owner_witness"):
  for q in b[k]:
   E=edge(*q["directed_raw_vertex_ids"]);rfaces={v[0]for v in r_owners[E]}
   need(rfaces=={q["exterior_owner_raw_polygon"],q["other_owner_raw_polygon"]} and raw["lineage"][q["exterior_owner_raw_polygon"]]==q["exterior_parent_lineage_id"]and raw["lineage"][q["other_owner_raw_polygon"]]==q["other_parent_lineage_id"],"Actual raw edge parent ownership differs")
raw_body=geometry(raw,world)
mods=[(m,m.levels,m.render_levels)for m in old.modifiers];need(len(mods)==1 and mods[0][0].type=="SUBSURF"and mods[0][0].subdivision_type=="CATMULL_CLARK","Unexpected source evaluation modifier")
for m,x,y in mods:m.levels=m.render_levels=1
bpy.context.view_layer.update();deps=bpy.context.evaluated_depsgraph_get();ev=old.evaluated_get(deps);me=ev.to_mesh(preserve_all_data_layers=True,depsgraph=deps)
try:
 E=read_mesh(me);need((len(E["vertices"]),len(E["triangles"]))==(41764,83524),"Actual S1 source counts differ")
 need(frows(ev.matrix_world)==frows(world),"Actual evaluated world transform differs")
 expected={raw["lineage"][i]:len(f)for i,f in enumerate(raw["faces"])}
 need(Counter(E["lineage"])==Counter(expected),"Actual S1 child polygon lineage/count differs")
 need(all(len(f)==4 for f in E["faces"]),"Expected actual Catmull-Clark child quads")
 e_owners=owners(E["faces"]);S1_body=geometry(E,world)
 custom=frows(q.vector for q in me.corner_normals) if me.has_custom_normals else None
finally:
 ev.to_mesh_clear()
 for m,x,y in mods:m.levels=x;m.render_levels=y
 bpy.context.view_layer.update()
need(raw_state(old)==raw_before and sha(src)==EXPECTED,"Original geometry/metadata/source file changed")
# Freeze actual evaluated loop triangles explicitly. Never split a raw quad
# via assumed diagonal; use exact evaluated actual loop corner rows.
mesh=bpy.data.meshes.new("Fate_Primary02_S1_NeutralFixedTriangles_DRAFT")
mesh.from_pydata(E["vertices"],[],[p["vertices"]for p in E["triangles"]]);mesh.update()
obj=bpy.data.objects.new("Fate_Primary02_S1_FixedEyeInkOwner_DRAFT",mesh);scene.collection.objects.link(obj);obj.matrix_world=world.copy();bpy.context.view_layer.update();need(frows(obj.matrix_world)==frows(world),"Actual fixed source world transform changed")
need(frows(v.co for v in mesh.vertices)==E["vertices"]and len(mesh.polygons)==len(E["triangles"]),"Fixed actual S1 vertex/triangle rows changed")
for mat in old.data.materials:mesh.materials.append(mat)
need([x.name if x else None for x in mesh.materials]==E["materials"],"Fixed material slot ordering differs")
uv_records={}
for name,l in E["uv"].items():
 dst=mesh.uv_layers.new(name=name);dst.active_render=l["render"];count=0
 for p,t in zip(mesh.polygons,E["triangles"]):
  need(list(p.vertices)==t["vertices"],"Actual fixed triangle ordered vertices differ")
  for u,v in zip(p.loop_indices,t["loops"]):
   dst.data[u].uv=l["rows"][v];need(list(dst.data[u].uv)==l["rows"][v],"Fixed actual S1 UV corner differs");count+=1
 uv_records[name]={"exact_source_loop_corner_count":count,"fixed_loop_rows_sha256":canon(frows(q.uv for q in dst.data)),"render_active":bool(dst.active_render)}
if E["active_uv"] is not None:
 mesh.uv_layers.active=mesh.uv_layers[E["active_uv"]]
 need(mesh.uv_layers.active.name==E["active_uv"],"Fixed active UV differs")
# Blender may reallocate attribute RNA when a new layer is added. Create
# every layer first, then re-fetch by exact name and bulk assign actual
# immutable evaluated lineage. No coordinates/topology changed.
attr_names={"parent":ATTR,"child":"ART_EyeInk_EvaluatedChildPolygonID","triangle":"ART_EyeInk_EvaluatedTriangleOrdinal","corner":"ART_EyeInk_EvaluatedSourceLoopID"}
for k,n in attr_names.items():mesh.attributes.new(n,"INT","CORNER"if k=="corner"else"FACE")
corner_rows=[-1]*len(mesh.loops)
for p,t in zip(mesh.polygons,E["triangles"]):
 p.material_index=E["material_indices"][t["polygon"]];p.use_smooth=E["smooth_flags"][t["polygon"]]
 for dst,sour in zip(p.loop_indices,t["loops"]):corner_rows[dst]=sour
need(min(corner_rows)>=0,"Actual fixed corner lineage incomplete")
data_rows={"parent":[t["parent_lineage"]for t in E["triangles"]],"child":[t["polygon"]for t in E["triangles"]],"triangle":list(range(len(E["triangles"]))),"corner":corner_rows}
for k,n in attr_names.items():
 q=mesh.attributes[n];need(len(q.data)==len(data_rows[k]),"Actual allocated source lineage layer length differs");q.data.foreach_set("value",data_rows[k])
for k,n in attr_names.items():need([q.value for q in mesh.attributes[n].data]==data_rows[k],"Actual bulk source lineage differs")
if custom is not None:
 normals=[None]*len(mesh.loops)
 for p,t in zip(mesh.polygons,E["triangles"]):
  for k,u in zip(p.loop_indices,t["loops"]):normals[k]=custom[u]
 need(all(x is not None for x in normals),"Actual custom corner normal lineage incomplete")
 mesh.normals_split_custom_set(normals)
mesh.update();mesh.calc_loop_triangles();need([(t.polygon_index,list(t.vertices))for t in mesh.loop_triangles]==[(i,p["vertices"])for i,p in enumerate(E["triangles"])],"Fixed actual triangle tessellation changed")
need(lineage(mesh)==[x["parent_lineage"]for x in E["triangles"]],"Fixed actual parent lineage mismatch")
fixed_rows=read_mesh(mesh);fixed_body=geometry(fixed_rows,obj.matrix_world)
need(fixed_body["actual_world_vertex_rows_sha256"]==S1_body["actual_world_vertex_rows_sha256"]and fixed_body["actual_nonadjacent_bvh_pairs"]==S1_body["actual_nonadjacent_bvh_pairs"]and fixed_body["actual_min_triangle_area_m2"]==S1_body["actual_min_triangle_area_m2"],"Fixed actual source body geometry differs from S1")
need(fixed_body["actual_degenerate_triangles"]==0,"Actual fixed source degeneracy")
fixed_owners=owners(fixed_rows["faces"])
# Actual evaluated edge → original raw parent pair, no guessed index or
# nearest coordinate. Match unique pairs explicitly from exact raw metadata.
pairs=defaultdict(list)
for e,own in e_owners.items():
 q=sorted(E["lineage"][x[0]]for x in own)
 if q[0]!=q[1]:pairs[tuple(q)].append(e)
def map_cycle(rows):
 chain_sets=[];edge_sets=[]
 for q in rows:
  k=tuple(sorted((q["exterior_parent_lineage_id"],q["other_parent_lineage_id"])));ed=pairs[k];need(len(ed)==2 and len(set(ed))==2,"Expected exactly two actual child boundary edges per unique raw parent pair")
  V={x for e in ed for x in e};need(len(V)==3 and len(set(ed[0])&set(ed[1]))==1,"Actual subdivided edge chain split ambiguous")
  chain_sets.append(V);edge_sets.append(set(ed))
 result=[];mapping={};used=set()
 for i,q in enumerate(rows):
  prev=chain_sets[i-1];cur=chain_sets[i];nxt=chain_sets[(i+1)%len(rows)];p=cur&prev;t=cur&nxt;need(len(p)==len(t)==1 and p!=t,"Actual consecutive raw boundary child chain endpoint ambiguous")
  x=next(iter(p));z=next(iter(t));y=next(iter(cur-{x,z}));need(edge(x,y)in edge_sets[i]and edge(y,z)in edge_sets[i],"Actual subdivided directed edge chain not contiguous")
  need(not set((x,y))&used,"Actual mapped edge cycle repeats vertex");used.update((x,y));result.extend((x,y));mapping[tuple(q["directed_raw_vertex_ids"])]=[x,y,z]
 need(len(result)==68 and len(used)==68,"Expected exact 34→68 directed boundary cycle")
 return result,mapping
def oriented_chain(m,x,y):
 if (x,y)in m:return m[x,y]
 need((y,x)in m,"Raw directed upper arc edge not in mapped rim");return list(reversed(m[y,x]))
def tri_row(i):
 t=E["triangles"][i];need(t["vertices"]==list(mesh.polygons[i].vertices),"Actual station triangle source drift")
 return {"fixed_triangle_id":i,"evaluated_child_polygon":t["polygon"],"source_parent_lineage_id":t["parent_lineage"],"ordered_fixed_vertices":t["vertices"],"ordered_actual_source_loop_corners":t["loops"],"actual_world_vertex_positions":[list(world@Vector(E["vertices"][j]))for j in t["vertices"]]}
bs={};safe_stats={}
for side,b in P["side_plans"].items():
 rim,rmap=map_cycle(b["raw_rim_edge_parent_owner_witness"]);outer,omap=map_cycle(b["raw_outer_edge_parent_owner_witness"]);need(not set(rim)&set(outer),"Mapped rim and support overlap")
 up=b["existing_directed_upper_arc_actual_vertex_ids"];upper=[]
 for x,y in zip(up,up[1:]):
  z=oriented_chain(rmap,x,y)
  if upper:need(upper[-1]==z[0],"Actual upper chain disconnected");upper.extend(z[1:])
  else:upper=z.copy()
 need(len(upper)==27 and len(set(upper))==27,"Expected 13→26 upper directed edges")
 parent_band=set(b["actual_parent_face_lineage_ids"]);band_faces=[i for i,t in enumerate(E["triangles"])if t["parent_lineage"]in parent_band]
 # Canonical stage1 neutral closed-rim draft support review only (no line).
 band=I.band(obj,side,"CLOSED_RIM_DRAFT",rim,outer,upper,band_faces)
 need(band["closed_rim_draft_only"]and band["open_retopo_witness_sha256"]is None and not band["artist_face_acceptance"],"Closed-rim draft boundary lost")
 S=set(band_faces);stations=[]
 for q in b["proposed_upper_station_sectors"]:
  j=q["upper_arc_ordinal"];x,y=q["directed_raw_rim_edge"];z=oriented_chain(rmap,x,y);di=1 if j==12 else 0;Edir=z[di:di+2];oo=fixed_owners[edge(*Edir)]
  chosen=[t[0]for t in oo if t[0]in S];poster=[t[0]for t in oo if t[0]not in S];need(len(chosen)==len(poster)==1,"Actual selected fixed margin edge owner ambiguous")
  near=q["actual_two_upper_support_quads"][1]["actual_parent_face_lineage_id"];far=q["actual_two_upper_support_quads"][0]["actual_parent_face_lineage_id"]
  need(E["triangles"][chosen[0]]["parent_lineage"]==near and E["triangles"][poster[0]]["parent_lineage"]==q["actual_rim_edge_parent_owner_pair"][1],"Actual station selected source parent ownership differs")
  candidate=[i for i,t in enumerate(E["triangles"])if t["parent_lineage"]==far]
  need(len(candidate)==8 and all(i in S for i in candidate),"Actual farther support child triangle count differs")
  stations.append({"upper_arc_ordinal":j,"actual_raw_directed_edge":q["directed_raw_rim_edge"],"actual_evaluated_subedge_index":di,"actual_fixed_directed_margin_edge":Edir,"actual_exterior_triangle_for_margin_and_center":tri_row(chosen[0]),"actual_adjacent_posterior_triangle":tri_row(poster[0]),"actual_farther_support_triangle_candidates":[tri_row(i)for i in candidate],"actual_farther_triangle_selected":False,"no_artist_line_mesh_authored":True})
 bs[side]={"fixed_closed_rim_band_witness":band,"actual_fixed_rim_cycle":rim,"actual_fixed_outer_cycle":outer,"actual_fixed_directed_upper_arc":upper,"raw_to_fixed_rim_edge_chains":[{"raw_directed_edge":list(k),"actual_fixed_chain":v}for k,v in rmap.items()],"raw_to_fixed_outer_edge_chains":[{"raw_directed_edge":list(k),"actual_fixed_chain":v}for k,v in omap.items()],"actual_station_source_triangles_for_manual_review":stations}
 safe_stats[side]={"actual_fixed_rim_vertices":len(rim),"actual_fixed_outer_vertices":len(outer),"actual_fixed_upper_arc_vertices":len(upper),"actual_fixed_selected_exterior_triangles":len(S),"actual_parent_edge_chains_proven_each_cycle":len(rmap),"exact_band_witness_sha256":canon(band),"actual_source_station_count":len(stations),"source_side_draft_only":True,"actual_artist_strip_authored":False}
need(not set(bs["L"]["fixed_closed_rim_band_witness"]["selected_triangle_faces"])&set(bs["R"]["fixed_closed_rim_band_witness"]["selected_triangle_faces"]),"Left/right fixed actual band faces overlap")
# Actual source review remains skin-only. Remove original from output scene
# (the immutable input file stays unchanged). No line or eye creation.
need(raw_state(old)==raw_before and sha(src)==EXPECTED,"Original in-memory/file source changed before save")
bpy.data.objects.remove(old,do_unlink=True)
need([o.name for o in scene.objects if o.type=="MESH"]==[obj.name],"Unexpected additional output geometry")
obj["fate_eyeink_fixed_neutral_draft_only"]=True;obj["source_primary02_sha256"]=EXPECTED;obj["fate_art_staged"]=False;obj["fate_artist_art_accepted"]=False
# Private station IDs/world positions remain separate, no user reference.
private={"kind":"actual_fixed_neutral_source_eyeink_band_and_station_triangle_metadata","input_source_sha256":EXPECTED,"input_metadata_plan_sha256":PLAN,"fixed_object":obj.name,"fixed_skin_world_geometry_sha256":fixed_body["actual_world_vertex_rows_sha256"],"sides":bs,"artist_line_mesh_authored":False,"runtime_signed":False}
(out/"private-actual-fixed-band-station-witness.json").write_text(json.dumps(private,indent=2))
bpy.context.preferences.filepaths.save_version=0;target=out/"Fate-Primary02-ActualS1-FixedEyeInkOwner-DRAFT.blend";bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)
need(sha(src)==EXPECTED,"Original immutable source file changed")
doc={"kind":"actual_primary02_neutral_S1_fixed_triangle_eyeink_source_revision","input_source_sha256":EXPECTED,"input_source_unchanged":True,"input_source_in_memory_unchanged_before_removal":True,"input_actual_source_receipt_sha256":sha(old_receipt),"raw_parent_metadata_plan_sha256":PLAN,"hardened_source_module_sha256":MODULE,"fixed_source_sha256":sha(target),"private_actual_station_witness_sha256":sha(out/"private-actual-fixed-band-station-witness.json"),"actual_raw_original_geometry_separate":raw_body,"actual_original_subsurf1_geometry_separate":S1_body,"actual_fixed_neutral_geometry":fixed_body,"prior_raw_absolute_body_gate_pass":A["strict_absolute_skin_geometry_pass"],"fixed_source_world_vertices_exact":True,"fixed_source_actual_triangles_exact":True,"fixed_source_parent_face_lineage_exact":True,"fixed_source_parent_corner_attrs_sha256":canon({k:[q.value for q in mesh.attributes[n].data]for k,n in attr_names.items()}),"fixed_source_uv_corner_copy_exact":uv_records,"custom_normals_present_and_transferred":bool(custom),"actual_closed_rim_source_band_witnesses":safe_stats,"original_skin_art_accepted":False,"artist_line_mesh_authored":False,"artist_farther_support_selected":False,"actual_skin_only_source":True,"native_or_pose_accepted":False}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps(doc,indent=2))
