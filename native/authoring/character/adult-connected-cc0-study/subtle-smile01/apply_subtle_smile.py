"""Actual FaceStyle01 source, preserving identity geometry and source archive.
Independent additive editable subtle smile expression key, actual raw/evaluated samples.
No new product asset admission or art acceptance.
"""
import bpy,sys,json,hashlib
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from collections import Counter
source,source_receipt,selection,delta,solve_receipt,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def need(ok,msg):
 if not ok:raise ValueError(msg)
before=sha(source);r=json.loads(source_receipt.read_text());s=json.loads(selection.read_text());D=json.loads(delta.read_text());q=json.loads(solve_receipt.read_text())
need(before==r["candidate_source_sha256"] and sha(delta)==q["smile_delta_sha256"] and sha(selection)==q["smile_selection_sha256"]==D["smile_selection_sha256"] and r["style_delta_sha256"]==q["style_delta_sha256"]==D["style_delta_sha256"],"Exact FaceStyle01 prior and smile solve provenance changed")
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);scene=bpy.context.scene
body=scene.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"];eyes=[scene.objects["Fate_Artist_CC0_Eye_"+side+"_Draft"]for side in ("L","R")];objs=[body]+eyes
orb="FATE_ARTIST_OrbitalAlmond_EnclosedSocket02";style="FATE_ARTIST_ConnectedFaceStyle01";name="FATE_ARTIST_EXPR_SubtleSmile01"
for o in objs:
 expected={"Basis",orb,style}if o==body else {"Basis",orb}
 need(o.type=="MESH"and o.data.shape_keys and set(o.data.shape_keys.key_blocks.keys())==expected,"Unexpected existing anatomy keys")
 o.data.shape_keys.key_blocks[orb].value=1
body.data.shape_keys.key_blocks[style].value=1
def identity_digest():
 return digest({o.name:{k.name:[list(v.co)for v in k.data]for k in o.data.shape_keys.key_blocks if k.name!=name}for o in objs})
identity_before=identity_digest()
def actual_neutral_eval_digest():
 bpy.context.view_layer.update();deps=bpy.context.evaluated_depsgraph_get();stream={}
 for o in objs:
  ev=o.evaluated_get(deps);m=ev.to_mesh()
  stream[o.name]={"vertices":[list(v.co)for v in m.vertices],"polygons":[list(p.vertices)for p in m.polygons]}
  ev.to_mesh_clear()
 return digest(stream)
neutral_before=actual_neutral_eval_digest()
b=body.data.shape_keys.key_blocks["Basis"];old=body.data.shape_keys.key_blocks[orb];st=body.data.shape_keys.key_blocks[style]
need(digest({"vertices":[list(v.co)for v in b.data],"faces":[list(p.vertices)for p in body.data.polygons]})==s["source_topology_sha256"]==D["body_topology_sha256"],"Exact source basis topology changed")
need(len(D["body_relative_displacement"])==len(b.data),"Expression solve length differs")
k=body.shape_key_add(name=name,from_mix=False);k.relative_key=b;k.value=0
exact=0;changed=0;maximum=0
for i,p in enumerate(b.data):
 x=Vector(D["body_relative_displacement"][i]);k.data[i].co=p.co+x
 combined=p.co+(old.data[i].co-p.co)+(st.data[i].co-p.co)+(k.data[i].co-p.co)
 expect=p.co+Vector(D["body_combined_displacement"][i])
 need((combined-expect).length<5e-7,"Combined actual expression vertex delta mismatch")
 d=(k.data[i].co-p.co).length
 if x.length==0:need(d==0,"Protected actual identity vertex changed");exact+=1
 if d>1e-7:changed+=1
 maximum=max(maximum,d)
need(identity_digest()==identity_before,"Existing identity key vertices changed")
for side in ("L","R"):body.vertex_groups.new(name="ART_CC0_Smile_cheek."+side).add(s["cheek_path"][side],1.0,"REPLACE")
for label in ("mouth_corner_L","mouth_corner_R","mouth_upper_middle","mouth_lower_middle"):
 body.vertex_groups.new(name="ART_CC0_Smile_"+label).add([s[label]],1.0,"REPLACE")
for m in body.modifiers:
 need(m.type=="SUBSURF","Unexpected source modifier");m.levels=m.render_levels=1
# Same original strict geometry gates; new relative to actual graph02
# endpoint before additional expression. Existing graph02 contact rejected stays.
def fan(m):return [(q[0],q[i],q[i+1])for p in m.polygons for q in [tuple(p.vertices)]for i in range(1,len(q)-1)]
def raw(o,alpha):
 B=o.data.shape_keys.key_blocks["Basis"];O=o.data.shape_keys.key_blocks[orb]
 if o==body:
  K=o.data.shape_keys.key_blocks[name];S=o.data.shape_keys.key_blocks[style];V=[o.matrix_world@(p.co+(c.co-p.co)+(st.co-p.co)+(k.co-p.co)*alpha)for p,c,st,k in zip(B.data,O.data,S.data,K.data)]
 else:V=[o.matrix_world@c.co for c in O.data]
 return V,fan(o.data)
def ev(o):
 d=bpy.context.evaluated_depsgraph_get();e=o.evaluated_get(d);m=e.to_mesh();V=[e.matrix_world@p.co for p in m.vertices];T=fan(m);e.to_mesh_clear();return V,T
def tree(V,T):return BVHTree.FromPolygons(V,T,all_triangles=True)
def selfhits(V,T,ids):
 ts=[T[i]for i in ids];b=tree(V,ts);return {(ids[a],ids[c])for a,c in b.overlap(b)if a<c and not set(ts[a])&set(ts[c])}
def pair_hits(V,T,ids,EV,ET):
 A=tree(V,[T[i]for i in ids]);B=tree(EV,ET);return {(ids[a],b)for a,b in A.overlap(B)}
def orientation(base,V,T,ids):
 am=1.;dm=1.;low=rev=0
 for i in ids:
  a,b,c=T[i];n=(base[b]-base[a]).cross(base[c]-base[a]);o=(V[b]-V[a]).cross(V[c]-V[a])
  if n.length<=1e-12:continue
  area=o.length/n.length;dot=n.normalized().dot(o.normalized())if o.length else -1
  am=min(am,area);dm=min(dm,dot);low+=area<.1;rev+=dot<=0
 return {"min_area_ratio":am,"min_rest_normal_dot":dm,"low_area_triangles":int(low),"reversed_triangles":int(rev)}
def audit(evaluated):
 get=lambda o,a:ev(o)if evaluated else raw(o,a)
 k.value=0;bpy.context.view_layer.update();BV,BT=get(body,0);E0=[get(o,0)for o in eyes]
 neck=(body.matrix_world@Vector((0,0,1.418))).z
 ids=[i for i,t in enumerate(BT)if any(BV[j].z>=neck-.012 for j in t)]
 orig_self=selfhits(BV,BT,ids);orig_eye=[pair_hits(BV,BT,ids,*e)for e in E0];rows=[]
 for alpha in (0.,.5,1.):
  k.value=alpha;bpy.context.view_layer.update()
  V,T=get(body,alpha);E=[get(o,alpha)for o in eyes]
  need(T==BT and all(ev[1]==base[1]for ev,base in zip(E,E0)),"Fixed source topology changed")
  pairs=selfhits(V,T,ids);ep=[pair_hits(V,T,ids,*e)for e in E]
  rows.append({"alpha":alpha,"region_triangles":len(ids),"body_orientation":orientation(BV,V,T,ids),"body_self_pairs":len(pairs),"new_body_nonadjacent_pairs":len(pairs-orig_self),"eye_body_pairs":[len(p)for p in ep],"eye_body_new_pairs":[len(p-b)for p,b in zip(ep,orig_eye)],"eye_eye_pairs":len(tree(*E[0]).overlap(tree(*E[1]))),"eye_max_vertex_delta_m":[max((v-b).length for v,b in zip(e[0],base[0]))for e,base in zip(E,E0)]})
 return rows
rawrows=audit(False);evalrows=audit(True)
k.value=0
need(actual_neutral_eval_digest()==neutral_before,"Actual neutral evaluated identity changed after expression authoring")
structural=all(row["body_orientation"]["low_area_triangles"]==row["body_orientation"]["reversed_triangles"]==row["new_body_nonadjacent_pairs"]==0 for row in rawrows+evalrows)
strict=all(row["body_self_pairs"]==row["eye_eye_pairs"]==row["body_orientation"]["low_area_triangles"]==row["body_orientation"]["reversed_triangles"]==0 and all(x==0 for x in row["eye_body_pairs"])for row in rawrows+evalrows)
k.value=0;scene["fate_artist_subtle_smile_experiment"]="FaceStyle01 neutral exact, distinct additive editable smile defaults off; no native expression admission"
body["fate_artist_art_accepted"]=False;body["fate_artist_sketch_only"]=True
target=out/"Fate-CC0-SubtleSmile01-EXPRESSION-DRAFT.blend";bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)
doc={"kind":"actual_style01_independent_subtle_smile_expression_geometry","source_sha256":before,"prior_receipt_sha256":sha(source_receipt),"selection_sha256":sha(selection),"smile_delta_sha256":sha(delta),"solve_receipt_sha256":sha(solve_receipt),"candidate_source_sha256":sha(target),"actual_source_unchanged":sha(source)==before,"actual_additive_body_vertices_changed":changed,"actual_additive_body_vertices_exactly_unchanged_when_delta_zero":exact,"actual_max_additive_delta_m":maximum,"actual_raw_poses":rawrows,"actual_subsurf1_poses":evalrows,"body_geometry_relative_to_style01_structural_pass":structural,"exact_existing_identity_keys_sha256":identity_before,"exact_existing_identity_keys_unchanged":identity_digest()==identity_before,"expression_default_weight":0.0,"exact_actual_neutral_evaluated_sha256":neutral_before,"actual_neutral_evaluated_unchanged":actual_neutral_eval_digest()==neutral_before,"strict_absolute_geometry_contact_pass":strict,"actual_visual_pending":True,"expression_acceptance":False,"runtime_accepted":False}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps(doc,indent=2))
