"""Actual read-only raw Smile01 two-new-pair localization, no exemptions."""
import bpy,sys,json,hashlib
from pathlib import Path
from mathutils.bvhtree import BVHTree
from mathutils import Vector
source,receipt,selection,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
 if not ok:raise ValueError(msg)
before=sha(source);r=json.loads(receipt.read_text());s=json.loads(selection.read_text());need(before==r["candidate_source_sha256"],"Exact candidate required")
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);o=bpy.context.scene.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"];m=o.data
keys=m.shape_keys.key_blocks;B=keys["Basis"];O=keys["FATE_ARTIST_OrbitalAlmond_EnclosedSocket02"];S=keys["FATE_ARTIST_ConnectedFaceStyle01"];K=keys["FATE_ARTIST_EXPR_SubtleSmile01"]
V0=[p.co+(q.co-p.co)+(w.co-p.co)for p,q,w in zip(B.data,O.data,S.data)]
V1=[p+(k.co-b.co)for p,k,b in zip(V0,K.data,B.data)]
T=[];F=[]
for p in m.polygons:
 q=tuple(p.vertices)
 for j in range(1,len(q)-1):T.append((q[0],q[j],q[j+1]));F.append(p.index)
neck_world=(o.matrix_world@Vector((0,0,1.418))).z
ids=[i for i,t in enumerate(T)if any((o.matrix_world@V0[j]).z>=neck_world-.012 for j in t)]
def pairs(V):
 ts=[T[i]for i in ids];tree=BVHTree.FromPolygons([o.matrix_world@v for v in V],ts,all_triangles=True)
 return {(ids[a],ids[b])for a,b in tree.overlap(tree)if a<b and not set(ts[a])&set(ts[b])}
P0,P1=pairs(V0),pairs(V1);new=sorted(P1-P0);need(len(new)==2,"Actual strict failure pair count changed")
# Exact actual source oral-region cuts classify pair triangle ownership.
adj=[set()for _ in V0]
for e in m.edges:
 a,b=e.vertices;adj[a].add(b);adj[b].add(a)
def cut(row,n):
 U=set(range(len(V0)))-set(row);C=[]
 while U:
  a=U.pop();q={a};queue=[a]
  while queue:
   a=queue.pop()
   for b in adj[a]&U:U.remove(b);q.add(b);queue.append(b)
  C.append(q)
 need(sorted(map(len,C))==[n,len(V0)-n-len(row)],"Exact oral region cut changed")
 return min(C,key=len)|set(row)
M=cut(s["oral_rim"],320);C=cut(s["lip_crest"],360);O0=cut(s["lip_vermilion_outer"],400);P=cut(s["lip_skin_support"],440)
def tri(i):
 t=T[i];v=set(t);region="OralInternal"if v<=M else "RimCrestStrip"if v<=C else "Vermilion"if v<=O0 else "OuterLipSkin"if v<=P else "ExternalFace"
 return {"body_fan_triangle":i,"source_polygon":F[i],"source_vertices":list(t),"region":region,"neutral_local_centroid":list(sum((V0[j]for j in t),Vector())/3),"smile_local_centroid":list(sum((V1[j]for j in t),Vector())/3),"actual_vertex_max_delta_m":max((V1[j]-V0[j]).length for j in t)}
doc={"kind":"actual_smile01_raw_pair_localization","source_sha256":before,"source_receipt_sha256":sha(receipt),"style_selection_sha256":sha(selection),"source_unchanged":sha(source)==before,"raw_neutral_pairs":len(P0),"raw_full_smile_pairs":len(P1),"new_pairs":[[tri(a),tri(b)]for a,b in new],"strict_contact_accepted":False,"expression_accepted":False,"runtime_accepted":False}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps(doc,indent=2))
