"""Actual distinct primary connected head-neck rest-shape design study.
Exact previous clinical source unchanged; independent additive editable key,
skin-only prototype, clinical spherical eye meshes excluded from new draft.
Strict full-body actual raw/evaluated orientation and self-contact review.
No production signing; new eye surface not yet authored.
"""
import bpy,sys,json,hashlib
from pathlib import Path
from mathutils import Vector,Matrix
from mathutils.bvhtree import BVHTree
source,source_receipt,orbit_selection,style_selection,delta,solve_receipt,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def need(ok,msg):
 if not ok:raise ValueError(msg)
before=sha(source);r=json.loads(source_receipt.read_text());o=json.loads(orbit_selection.read_text());s=json.loads(style_selection.read_text());D=json.loads(delta.read_text());q=json.loads(solve_receipt.read_text())
need(before==r["candidate_source_sha256"] and sha(delta)==q["primary_delta_sha256"] and sha(orbit_selection)==D["orbit_selection_sha256"]==q["orbit_selection_sha256"] and sha(style_selection)==D["style_selection_sha256"]==q["style_selection_sha256"] and r["style_delta_sha256"]==D["style_delta_sha256"]==q["style_delta_sha256"],"Exact prior connected source provenance changed")
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);scene=bpy.context.scene
body=scene.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"];eyes=[scene.objects["Fate_Artist_CC0_Eye_"+side+"_Draft"]for side in ("L","R")];objs=[body]+eyes
orb="FATE_ARTIST_OrbitalAlmond_EnclosedSocket02";style="FATE_ARTIST_ConnectedFaceStyle01";name="FATE_ARTIST_PRIMARY_MatureNeutral01"
for ob in objs:
 expected={"Basis",orb,style}if ob==body else {"Basis",orb};need(ob.type=="MESH"and ob.data.shape_keys and set(ob.data.shape_keys.key_blocks.keys())==expected,"Exact prior study key inventory changed")
 ob.data.shape_keys.key_blocks[orb].value=1
body.data.shape_keys.key_blocks[style].value=1
b=body.data.shape_keys.key_blocks["Basis"];O=body.data.shape_keys.key_blocks[orb];S=body.data.shape_keys.key_blocks[style]
need(digest({"vertices":[list(v.co)for v in b.data],"faces":[list(p.vertices)for p in body.data.polygons]})==o["source_topology_sha256"]==s["source_topology_sha256"]==D["body_topology_sha256"],"Exact source topology or original basis changed")
retained_keys_before=digest({k.name:[list(x.co)for x in k.data]for k in (b,O,S)})
need(len(D["body_relative_displacement"])==len(b.data),"Source displacement length mismatch")
K=body.shape_key_add(name=name,from_mix=False);K.relative_key=b;K.value=0.
zero=0;maxdelta=0.;changed=0
for i,p in enumerate(b.data):
 x=Vector(D["body_relative_displacement"][i]);K.data[i].co=p.co+x
 combined=p.co+(O.data[i].co-p.co)+(S.data[i].co-p.co)+(K.data[i].co-p.co)
 expected=p.co+Vector(D["body_combined_displacement"][i]);need((combined-expected).length<5e-7,"Actual combined geometry differs from exact solve")
 delta_m=(K.data[i].co-p.co).length
 if x.length==0:need(delta_m==0,"Protected source vertex changed");zero+=1
 if delta_m>1e-7:changed+=1
 maxdelta=max(maxdelta,delta_m)
need(digest({k.name:[list(x.co)for x in k.data]for k in (b,O,S)})==retained_keys_before,"Previous editable identity geometry changed")
for modifier in body.modifiers:
 need(modifier.type=="SUBSURF","Unexpected actual source modifier");modifier.levels=modifier.render_levels=1
# Actual connected topology and existing artist region groups retained. Eye
# rim controls explicitly renamed for this distinct study (not rig weights).
for side,d in o["sides"].items():
 for label in ("rim","inner","outer","broad","upper_arc","lower_arc"):
  body.vertex_groups.new(name=f"ART_CC0_Primary_{label}.{side}").add(d[label],1.0,"REPLACE")
 body.vertex_groups.new(name=f"ART_CC0_Primary_canthi.{side}").add([d["canthus_inner"],d["canthus_outer"]],1.0,"REPLACE")
def fan(m):return [(q[0],q[i],q[i+1])for p in m.polygons for q in [tuple(p.vertices)]for i in range(1,len(q)-1)]
def raw(alpha):
 V=[body.matrix_world@(p.co+(c.co-p.co)+(st.co-p.co)+(k.co-p.co)*alpha)for p,c,st,k in zip(b.data,O.data,S.data,K.data)];return V,fan(body.data)
def ev():
 deps=bpy.context.evaluated_depsgraph_get();e=body.evaluated_get(deps);m=e.to_mesh();V=[e.matrix_world@p.co for p in m.vertices];T=fan(m);e.to_mesh_clear();return V,T
def selfhits(V,T):
 tree=BVHTree.FromPolygons(V,T,all_triangles=True)
 return {(a,c)for a,c in tree.overlap(tree)if a<c and not set(T[a])&set(T[c])}
def orientation(base,V,T):
 am=1.;dm=1.;low=rev=deg=0
 for a,b,c in T:
  n=(base[b]-base[a]).cross(base[c]-base[a]);v=(V[b]-V[a]).cross(V[c]-V[a])
  if n.length<=1e-12:deg+=1;continue
  area=v.length/n.length;dot=n.normalized().dot(v.normalized())if v.length else-1
  am=min(am,area);dm=min(dm,dot);low+=area<.1;rev+=dot<=0
 return {"min_area_ratio":am,"min_rest_normal_dot":dm,"low_area_triangles":int(low),"reversed_triangles":int(rev),"source_degenerate_triangles":int(deg)}
def audit(evaluated):
 get=lambda a:ev()if evaluated else raw(a)
 K.value=0;bpy.context.view_layer.update();base,T0=get(0);prior=selfhits(base,T0);rows=[]
 for a in (0.,.5,1.):
  K.value=a;bpy.context.view_layer.update();V,T=get(a);need(T==T0,"Actual source topology changed")
  pairs=selfhits(V,T);new=sorted(pairs-prior)
  rows.append({"alpha":a,"whole_body_triangle_count":len(T),"body_orientation":orientation(base,V,T),"whole_body_raw_nonadjacent_BVH_pairs":len(pairs),"new_body_raw_nonadjacent_BVH_pairs":len(new),"new_pair_source_triangle_ids":new[:100],"new_pair_list_truncated":len(new)>100})
 return rows
rawrows=audit(False);evalrows=audit(True)
relative=all(x["body_orientation"]["low_area_triangles"]==x["body_orientation"]["reversed_triangles"]==x["new_body_raw_nonadjacent_BVH_pairs"]==0 for x in rawrows+evalrows)
strict=all(x["body_orientation"]["low_area_triangles"]==x["body_orientation"]["reversed_triangles"]==x["body_orientation"]["source_degenerate_triangles"]==x["whole_body_raw_nonadjacent_BVH_pairs"]==0 for x in rawrows+evalrows)
# This candidate deliberately has no clinical eyeball. Existing source
# remains immutable and retains old eye assets; remove only from new DCC
# study copy. No ocular contact pass is claimed for an absent new surface.
for eye in eyes:bpy.data.objects.remove(eye,do_unlink=True)
K.value=1;bpy.context.view_layer.update()
newV,_=raw(1)
private_rims={}
for side,d in o["sides"].items():
 ids=d["rim"];pts=[newV[i]for i in ids]
 # Actual source coordinate frame suggestion only (no bone or ocular
 # shape admission). Axes +X across opening, +Y up, +Z outward -worldY.
 center=body.matrix_world@Vector(D["new_eyes_reference_centers"][side]);frame=bpy.data.objects.new(f"ART_CC0_Primary_EyeFrameCandidate.{side}",None);scene.collection.objects.link(frame)
 frame.matrix_world=Matrix(((1,0,0,center.x),(0,0,-1,center.y),(0,1,0,center.z),(0,0,0,1)));frame.empty_display_type="ARROWS";frame.empty_display_size=.025;frame.hide_render=True;frame["fate_prototype_frame_only"]=True;frame["not_a_gaze_pivot"]=True
 private_rims[side]={"vertex_ids":ids,"world_positions":[list(v)for v in pts],"upper_arc":d["upper_arc"],"lower_arc":d["lower_arc"],"canthus_inner":d["canthus_inner"],"canthus_outer":d["canthus_outer"],"suggested_frame_world_matrix":[list(x)for x in frame.matrix_world],"source_eye_mesh_present":False,"explicit_frame_review_required":True}
(out/"private-primary-rim-witness.json").write_text(json.dumps(private_rims,indent=2))
scene["fate_artist_primary_proportion_experiment"]="Distinct mature anime neutral connected skin-only prototype; clinical globes excluded, new artist eye surfaces pending"
body["fate_artist_prototype_skin_only"]=True;body["fate_artist_art_accepted"]=False
target=out/"Fate-CC0-MaturePrimaryNeutral01-SKIN-ONLY-DRAFT.blend";bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)
doc={"kind":"actual_cc0_mature_primary_neutral01_skin_source_geometry","source_sha256":before,"source_receipt_sha256":sha(source_receipt),"primary_delta_sha256":sha(delta),"solve_receipt_sha256":sha(solve_receipt),"candidate_source_sha256":sha(target),"actual_original_source_unchanged":sha(source)==before,"actual_existing_identity_keys_sha256":retained_keys_before,"actual_existing_identity_keys_unchanged":digest({k.name:[list(x.co)for x in k.data]for k in (b,O,S)})==retained_keys_before,"actual_additive_body_vertices_changed":changed,"actual_exact_zero_delta_body_vertices":zero,"actual_max_delta_m":maxdelta,"prototype_primary_default_weight":1.0,"actual_raw_whole_body":rawrows,"actual_subsurf1_whole_body":evalrows,"relative_skin_geometry_pass":relative,"strict_absolute_skin_geometry_pass":strict,"new_eyes_authored":False,"clinical_meshes_excluded_from_private_candidate":True,"eye_contact_test_pending":True,"private_rim_witness_sha256":sha(out/"private-primary-rim-witness.json"),"visual_pending":True,"art_accepted":False,"runtime_accepted":False}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps(doc,indent=2))
