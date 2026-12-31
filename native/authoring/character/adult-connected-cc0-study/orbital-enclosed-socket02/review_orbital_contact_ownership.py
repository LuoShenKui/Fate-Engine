"""Read-only anatomical source ownership witness for actual CC0 graph02.
No contact exemption. Cut graph exact artist-selected cycles. Compute raw and
actual level1 evaluated per-face ownership; report all new pair identities by
owner and conservative vertex depths. Source .blend never saved.
"""
import bpy,sys,json,hashlib
from pathlib import Path
from collections import Counter,defaultdict
from mathutils.bvhtree import BVHTree
from mathutils import Vector
source,selection,source_receipt,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def need(ok,msg):
 if not ok:raise ValueError(msg)
before=sha(source);receipt=json.loads(source_receipt.read_text());need(before==receipt["candidate_source_sha256"] and sha(selection)==receipt["selection_sha256"],"Exact candidate and explicit loops required")
sel=json.loads(selection.read_text());bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);s=bpy.context.scene
body=s.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"];eyes=[s.objects["Fate_Artist_CC0_Eye_"+k+"_Draft"]for k in ("L","R")];objs=[body]+eyes
key="FATE_ARTIST_OrbitalAlmond_EnclosedSocket02";m=body.data
need(digest({"vertices":[list(v.co)for v in m.shape_keys.key_blocks["Basis"].data],"faces":[list(p.vertices)for p in m.polygons]})==sel["source_topology_sha256"],"Actual basis graph changed")
adj=[set()for _ in m.vertices]
for e in m.edges:
 a,b=e.vertices;adj[a].add(b);adj[b].add(a)
def cut(row,n):
 U=set(range(len(adj)))-set(row);comps=[]
 while U:
  a=U.pop();q={a};queue=[a]
  while queue:
   a=queue.pop()
   for b in U&adj[a]:U.remove(b);q.add(b);queue.append(b)
  comps.append(q)
 need(sorted(map(len,comps))==[n,len(adj)-len(row)-n],"Exact anatomical cut changed")
 return min(comps,key=len)|set(row)
# Integer face IDs propagate to actual evaluated polygon children. This
# is independently checked for complete child-count ownership, no UV guess.
owners=["ExternalSkin"]*len(m.polygons)
for side,d in sel["sides"].items():
 I,R,O=(cut(d[name],n)for name,n in (("inner",216),("rim",264),("outer",288)))
 need(I<R<O,"Non-nested anatomical cuts")
 counts=Counter()
 for p in m.polygons:
  f=set(p.vertices)
  k="PosteriorSocket"if f<=I else "InnerLid"if f<=R else "OuterLid"if f<=O else None
  if k:
   need(owners[p.index]=="ExternalSkin","Bilateral owner overlap")
   owners[p.index]=side+"_"+k;counts[k]+=1
 need(counts=={"PosteriorSocket":225,"InnerLid":50,"OuterLid":24},"Unexpected anatomy face ownership")
attr=m.attributes.new("FATE_ARTIST_SourceFaceWitness","INT","FACE")
for i,a in enumerate(attr.data):a.value=i+1
for o in objs:o.data.shape_keys.key_blocks[key].value=0
for mod in body.modifiers:
 need(mod.type=="SUBSURF","Unexpected modifier")
 mod.levels=mod.render_levels=1
def stream(o,evaluated,alpha):
 if evaluated:
  d=bpy.context.evaluated_depsgraph_get();e=o.evaluated_get(d);mm=e.to_mesh();W=e.matrix_world
  V=[W@v.co for v in mm.vertices]
 else:
  mm=o.data;W=o.matrix_world;V=[W@a.co.lerp(b.co,alpha)for a,b in zip(mm.shape_keys.key_blocks["Basis"].data,mm.shape_keys.key_blocks[key].data)]
 P=[list(p.vertices)for p in mm.polygons];T=[];F=[]
 idx=[]
 if o==body:
  if evaluated:
   at=mm.attributes.get(attr.name);need(at is not None and at.domain=="FACE"and at.data_type=="INT","Actual subdivision did not preserve source-face witness")
   idx=[a.value-1 for a in at.data]
   need(all(0<=i<len(m.polygons)for i in idx),"Invalid propagated source face")
   need(Counter(idx)==Counter({p.index:len(p.vertices)for p in m.polygons}),"Subdivided source face child counts differ")
  else:idx=list(range(len(P)))
 for i,q in enumerate(P):
  for j in range(1,len(q)-1):
   T.append((q[0],q[j],q[j+1]));F.append(idx[i]if idx else i)
 if evaluated:e.to_mesh_clear()
 return V,T,F
def signed_near(tree,p):
 q,n,i,d=tree.find_nearest(p)
 return (p-q).dot(n)if q is not None else None
def metric(x):
 return {"min_m":min(x),"max_m":max(x),"mean_m":sum(x)/len(x)}if x else None
rows=[]
for evalmesh in (False,True):
 initial=None;BT0=None;F0=None
 for alpha in (0.,.5,1.):
  for o in objs:o.data.shape_keys.key_blocks[key].value=alpha
  bpy.context.view_layer.update()
  V,T,F=stream(body,evalmesh,alpha)
  if initial is None:BT0=T;F0=F
  need(T==BT0 and F==F0,"Actual topology/owner correspondence changed")
  tree=BVHTree.FromPolygons(V,T,all_triangles=True)
  allpairs=[];row={"actual_subsurf1":evalmesh,"alpha":alpha,"by_eye":{}}
  for side,o in zip(("L","R"),eyes):
   ev,et,ef=stream(o,evalmesh,alpha);eye=BVHTree.FromPolygons(ev,et,all_triangles=True);pairs=set(tree.overlap(eye));allpairs.append(pairs)
   base_pairs=set()if initial is None else initial[len(allpairs)-1]
   new=set()if initial is None else pairs-base_pairs
   def owner_stats(p):
    by=defaultdict(set);count=Counter()
    for i,j in p:
     owner=owners[F[i]];count[owner]+=1;by[owner].update(T[i])
    return {k:{"pair_count":count[k],"body_triangle_vertex_count":len(v),"nearest_eye_surface_signed_vertex_distance":metric([signed_near(eye,V[i])for i in v])}for k,v in sorted(by.items())}
   report={"pairs_total":len(pairs),"new_pair_count":len(new),"all_by_region":owner_stats(pairs),"new_by_region":owner_stats(new),"external_or_opposite_new_count":sum(1 for i,j in new if owners[F[i]]=="ExternalSkin"or not owners[F[i]].startswith(side+"_"))}
   # Actual raw rim vertex nearest-surface depth (not projected coverage).
   if not evalmesh:report["raw_rim_signed_nearest_distance"]=metric([signed_near(eye,V[i])for i in sel["sides"][side]["rim"]])
   row["by_eye"][side]=report
  if initial is None:initial=allpairs
  rows.append(row)
doc={"kind":"actual_cc0_graph02_anatomical_eye_pair_ownership","source_sha256":before,"selection_sha256":sha(selection),"candidate_receipt_sha256":sha(source_receipt),"base_face_ownership":dict(Counter(owners)),"actual_subsurf1_child_face_count_ownership_verified":True,"triangulation":"same face-first fan as strict source audit","signed_depth_limitations":"conservative nearest-surface vertex sample on each intersecting triangle; not exact penetration distance or aperture coverage, no intended-contact exemption","actual_rows":rows,"strict_source_contact_accepted":False,"art_accepted":False,"runtime_accepted":False,"source_unchanged":sha(source)==before}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps({"rows":[(x["actual_subsurf1"],x["alpha"],{k:(v["new_pair_count"],{a:b["pair_count"]for a,b in v["new_by_region"].items()},v["external_or_opposite_new_count"])for k,v in x["by_eye"].items()})for x in rows]},indent=2))
