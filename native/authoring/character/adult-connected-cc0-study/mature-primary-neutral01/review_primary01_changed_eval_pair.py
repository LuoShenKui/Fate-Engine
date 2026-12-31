"""Actual read-only changed evaluated BVH pair attribution, no exemptions."""
import bpy,sys,json,hashlib
from pathlib import Path
from collections import Counter
from mathutils import Vector
from mathutils.bvhtree import BVHTree
source,receipt,orbit_selection,style_selection,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
 if not ok:raise ValueError(msg)
before=sha(source);r=json.loads(receipt.read_text());o=json.loads(orbit_selection.read_text());s=json.loads(style_selection.read_text());need(before==r["candidate_source_sha256"],"Exact actual prototype required")
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);body=bpy.context.scene.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"];m=body.data
key=m.shape_keys.key_blocks["FATE_ARTIST_PRIMARY_MatureNeutral01"]
adj=[set()for _ in m.vertices]
for e in m.edges:
 a,b=e.vertices;adj[a].add(b);adj[b].add(a)
def cut(row,n):
 U=set(range(len(adj)))-set(row);C=[]
 while U:
  a=U.pop();q={a};queue=[a]
  while queue:
   a=queue.pop()
   for b in adj[a]&U:U.remove(b);q.add(b);queue.append(b)
  C.append(q)
 need(sorted(map(len,C))==[n,len(adj)-n-len(row)],"Exact source cut changed")
 return min(C,key=len)|set(row)
regions={"OralEnclosure":cut(s["lip_vermilion_outer"],400),"NasalEnclosure":cut(s["nasal_boundary"],136)}
for side,d in o["sides"].items():regions["Ocular_"+side]=cut(d["outer"],288)
attr=m.attributes.new("ART_SourceFaceWitness","INT","FACE")
for i,x in enumerate(attr.data):x.value=i+1
def ev(alpha):
 key.value=alpha;bpy.context.view_layer.update();d=bpy.context.evaluated_depsgraph_get();e=body.evaluated_get(d);q=e.to_mesh();V=[e.matrix_world@p.co for p in q.vertices];A=q.attributes.get(attr.name);need(A and A.domain=="FACE"and A.data_type=="INT","Source face witness did not propagate")
 owner=[x.value-1 for x in A.data];need(Counter(owner)==Counter({p.index:len(p.vertices)for p in m.polygons}),"Actual source-face child counts differ")
 T=[];F=[]
 for i,p in enumerate(q.polygons):
  x=list(p.vertices)
  for j in range(1,len(x)-1):T.append((x[0],x[j],x[j+1]));F.append(owner[i])
 e.to_mesh_clear();return V,T,F
def pairs(V,T):
 tree=BVHTree.FromPolygons(V,T,all_triangles=True)
 return {(a,b)for a,b in tree.overlap(tree)if a<b and not set(T[a])&set(T[b])}
V0,T0,F0=ev(0);V1,T1,F1=ev(1);need(T0==T1 and F0==F1,"Actual evaluated correspondence changed")
P0=pairs(V0,T0);P1=pairs(V1,T1);new=sorted(P1-P0);need(new==[(10852,10970)],"Actual prior recorded new pair mismatch")
def tri(i):
 sf=F1[i];p=m.polygons[sf];v=set(p.vertices);owners=[label for label,Q in regions.items()if v<=Q]
 return {"actual_evaluated_fan_triangle":i,"source_polygon":sf,"source_polygon_vertices":list(p.vertices),"source_anatomical_region":owners or ["OtherSkin"],"before_world_centroid":list(sum((V0[j]for j in T1[i]),Vector())/3),"after_world_centroid":list(sum((V1[j]for j in T1[i]),Vector())/3),"max_actual_evaluated_vertex_delta_m":max((V1[j]-V0[j]).length for j in T1[i])}
doc={"kind":"actual_mature_primary01_changed_eval_pair_localization","source_sha256":before,"source_receipt_sha256":sha(receipt),"source_unchanged":sha(source)==before,"actual_source_face_to_subsurf_child_ownership_verified":True,"prior_raw_BVH_pair_count":len(P0),"candidate_raw_BVH_pair_count":len(P1),"new_pairs":[[tri(a),tri(b)]for a,b in new],"removed_pair_ids":sorted(P0-P1),"strict_contact_accepted":False,"art_accepted":False,"runtime_accepted":False}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps(doc,indent=2))
