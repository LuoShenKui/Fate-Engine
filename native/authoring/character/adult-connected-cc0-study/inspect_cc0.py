import bpy,sys,json,hashlib
from pathlib import Path
from collections import Counter,defaultdict
from mathutils import Vector
source,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
bpy.ops.wm.read_factory_settings(use_empty=True)
names=["GEO-body_female_stylized","GEO-body_female_stylized.eye.L","GEO-body_female_stylized.eye.R","GEO-head_animation_realistic","GEO-head_stylized"]
with bpy.data.libraries.load(str(source),link=False) as (src,dst):
 print("contains",[(n,n in src.objects)for n in names])
 extra=[n for n in src.objects if "body" in n.lower() and "female" in n.lower() and "primitive" not in n.lower()]
 print("actual full female body candidates",extra)
 dst.objects=list(dict.fromkeys([n for n in names+extra if n in src.objects]))
rows={}
for o in dst.objects:
 if not o or o.type!="MESH":continue
 # Inspect original raw mesh and source transform prior to any derivation.
 bpy.context.scene.collection.objects.link(o);bpy.context.view_layer.update()
 m=o.data;v=[x.co.copy()for x in m.vertices];w=[o.matrix_world@x for x in v];faces=[tuple(p.vertices)for p in m.polygons];ef=Counter(tuple(sorted((a,b)))for q in faces for a,b in zip(q,q[1:]+q[:1]))
 adj=defaultdict(set)
 for a,b in ef:adj[a].add(b);adj[b].add(a)
 seen=set();components=[]
 for i in range(len(v)):
  if i in seen:continue
  stack=[i];part=set()
  while stack:
   a=stack.pop()
   if a in part:continue
   part.add(a);stack.extend(adj[a]-part)
  seen|=part;components.append(len(part))
 row={"vertices":len(v),"faces":len(faces),"face_counts":dict(Counter(map(len,faces))),"components":sorted(components,reverse=True),"boundary_edges":sum(x==1 for x in ef.values()),"nonmanifold_edges":sum(x>2 for x in ef.values()),"local_bounds":[[min(p[i]for p in v)for i in range(3)],[max(p[i]for p in v)for i in range(3)]],"world_bounds":[[min(p[i]for p in w)for i in range(3)],[max(p[i]for p in w)for i in range(3)]],"matrix_world":[list(x)for x in o.matrix_world],"parent":o.parent.name if o.parent else None,"modifiers":[{"name":x.name,"type":x.type,"show_viewport":x.show_viewport,"show_render":x.show_render}for x in o.modifiers],"shape_keys":[k.name for k in m.shape_keys.key_blocks]if m.shape_keys else[],"materials":[x.name if x else None for x in m.materials],"vertex_groups":[g.name for g in o.vertex_groups]}
 rows[o.name]=row;print(o.name,row)
# Preserve selective append in independent workfile. No changes to benchmark source.
bpy.ops.wm.save_as_mainfile(filepath=str(out/"private-cc0-selective-study.blend"),compress=True)
(out/"receipt.json").write_text(json.dumps({"source_sha256":hashlib.sha256(source.read_bytes()).hexdigest(),"scope":"CC0 licensed construction benchmark; exact selective append; no art approval","objects":rows},indent=2))
