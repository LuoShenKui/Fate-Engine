"""Read-only official CC0 Japanese anime six-head study mannequin metadata.
Open with scripts disabled. No full-body images or source modification.
"""
import bpy,sys,json,hashlib
from pathlib import Path
from collections import Counter
from mathutils import Vector
source,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(source);bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)
rows=[]
for o in bpy.data.objects:
 if o.type!="MESH":continue
 m=o.data;V=[o.matrix_world@v.co for v in m.vertices]
 if not V:continue
 adj=[set()for _ in V]
 for e in m.edges:
  a,b=e.vertices;adj[a].add(b);adj[b].add(a)
 U=set(range(len(V)));C=[]
 while U:
  x=U.pop();q={x};queue=[x]
  while queue:
   a=queue.pop()
   for b in adj[a]&U:U.remove(b);q.add(b);queue.append(b)
  C.append(q)
 def bbox(vs):return [[min(V[i][a]for i in vs)for a in range(3)],[max(V[i][a]for i in vs)for a in range(3)]]
 edge_count=Counter();polys=Counter()
 for p in m.polygons:
  q=list(p.vertices);polys[len(q)]+=1
  for a,b in zip(q,q[1:]+q[:1]):edge_count[tuple(sorted((a,b)))]+=1
 rows.append({"object":o.name,"mesh":m.name,"verts":len(V),"faces":len(m.polygons),"polygon_corner_counts":dict(polys),"world_bbox":bbox(set(range(len(V)))),"components":[{"vertices":len(q),"bbox":bbox(q)}for q in sorted(C,key=len,reverse=True)[:24]],"boundary_edges":sum(n==1 for n in edge_count.values()),"nonmanifold_edge_counts":sum(n>2 for n in edge_count.values()),"materials":[m.name if m else None for m in o.data.materials],"modifiers":[{"name":m.name,"type":m.type}for m in o.modifiers],"shape_keys":list(o.data.shape_keys.key_blocks.keys())if o.data.shape_keys else [],"hidden_render":o.hide_render,"matrix_world":[list(row)for row in o.matrix_world]})
doc={"kind":"actual_artist_cc0_anime_practice_source_metadata","source_sha256":before,"source_unchanged":sha(source)==before,"objects":rows,"scene":bpy.context.scene.name,"nonmesh_objects":[[o.name,o.type]for o in bpy.data.objects if o.type!="MESH"],"reference_only":True}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps(doc,indent=2))
