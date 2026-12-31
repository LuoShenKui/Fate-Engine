"""Actual original CC0 anime woman head-only visual reference.
Open source without scripts; preserve author modifier-evaluated head meshes,
source positions/materials, no body objects in separate private reference.
No adoption, no source edits, no lower body images.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from collections import Counter
from mathutils import Vector
source,metadata,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def need(ok,msg):
 if not ok:raise ValueError(msg)
before=sha(source);r=json.loads(metadata.read_text());need(before==r["source_sha256"],"Exact source provenance")
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);scene=bpy.context.scene;deps=bpy.context.evaluated_depsgraph_get()
names=["Cube.003","Cube.002","Cube.001","Circle.001","Circle.002","NurbsCurve.001","NurbsCurve.002","NurbsCurve.003"]
# Actual original authored head-local object bounds from metadata. Do not
# import Plane body or any torso/leg arms/clothing into render reference.
need(all(n in scene.objects and scene.objects[n].type=="MESH"for n in names),"Actual exact named head objects absent")
orig=list(bpy.data.objects);stage=bpy.data.collections.new("Konserwa_CC0_HeadOnly_Reference");scene.collection.children.link(stage)
allV=[];rows=[];copies=[]
def geometry(V,F):
 adj=[set()for _ in V];ec=Counter()
 for f in F:
  for a,b in zip(f,f[1:]+f[:1]):adj[a].add(b);adj[b].add(a);ec[tuple(sorted((a,b)))]+=1
 U=set(range(len(V)));C=[]
 while U:
  a=U.pop();q={a};queue=[a]
  while queue:
   a=queue.pop()
   for j in adj[a]&U:U.remove(j);q.add(j);queue.append(j)
  C.append(q)
 own={i:k for k,q in enumerate(C)for i in q};bounds=lambda q:[[min(V[i][a]for i in q)for a in range(3)],[max(V[i][a]for i in q)for a in range(3)]]
 by=Counter();bad=Counter()
 for (a,b),n in ec.items():by[own[a]]+=n==1;bad[own[a]]+=n>2
 return {"vertices":len(V),"polygons":len(F),"polygon_corner_counts":dict(Counter(len(f)for f in F)),"components":len(C),"boundary_edges":sum(by.values()),"nonmanifold_edges":sum(bad.values()),"component_rows":[{"vertices":len(q),"bbox":bounds(q),"boundary_edges":by[k],"nonmanifold_edges":bad[k]}for k,q in sorted(enumerate(C),key=lambda x:-len(x[1]))],"bbox":bounds(set(range(len(V))))}
for n in names:
 o=scene.objects[n];raw=o.data;V0=[o.matrix_world@v.co for v in raw.vertices];F0=[list(p.vertices)for p in raw.polygons]
 e=o.evaluated_get(deps);m=bpy.data.meshes.new_from_object(e,preserve_all_data_layers=True,depsgraph=deps)
 m.transform(e.matrix_world);V=[v.co.copy()for v in m.vertices];F=[list(p.vertices)for p in m.polygons]
 need(V and min(v.z for v in V)>.55,"Unexpected body geometry in head-only evaluated object")
 copy=bpy.data.objects.new("Konserwa_CC0_"+n,m);stage.objects.link(copy);copies.append(copy);allV+=V
 mats=[]
 for mat in m.materials:
  if mat is None:mats.append(None);continue
  mats.append({"name":mat.name,"actual_diffuse_color":list(mat.diffuse_color),"use_nodes":mat.use_nodes,"shader_node_types":dict(Counter(x.type for x in mat.node_tree.nodes))if mat.use_nodes and mat.node_tree else {}})
 rows.append({"source_object":n,"private_head_object":copy.name,"raw_geometry":geometry(V0,F0),"actual_evaluated_geometry":geometry(V,F),"actual_materials":mats,"actual_evaluated_geometry_sha256":digest({"vertices":[list(v)for v in V],"faces":F}),"source_modifier_types":[m.type for m in o.modifiers]})
# Record source neck/body seam coordinates only; do not retain body mesh
# or show it in image. Actual nearest boundary on original authored head
# and original body top, meter units source object world transform.
body=scene.objects.get("Plane");head=scene.objects.get("Cube.003")
seam=None
if body and head:
 def boundary_points(o):
  e=o.evaluated_get(deps);m=e.to_mesh();V=[e.matrix_world@v.co for v in m.vertices];ec=Counter()
  for p in m.polygons:
   q=list(p.vertices)
   for a,b in zip(q,q[1:]+q[:1]):ec[tuple(sorted((a,b)))]+=1
  ids={i for e,n in ec.items()if n==1 for i in e};pts=[V[i]for i in ids];e.to_mesh_clear();return pts
 H=boundary_points(head);B=boundary_points(body)
 if H and B:
  bottom=min(v.z for v in H);h=[v for v in H if v.z<bottom+.015];top=max(v.z for v in B);b=[v for v in B if v.z>top-.02]
  if h and b:
   d=[min((x-y).length for y in b)for x in h];seam={"head_bottom_boundary_points":len(h),"body_top_boundary_points":len(b),"head_to_body_nearest_min_m":min(d),"head_to_body_nearest_max_m":max(d),"exact_1mm_matches":sum(x<=.001 for x in d),"scope":"source boundary diagnostic only; no torso render"}
for o in orig:bpy.data.objects.remove(o,do_unlink=True)
for m in list(bpy.data.meshes):
 if m.users==0:bpy.data.meshes.remove(m)
need(set(o.name for o in scene.objects if o.type=="MESH")==set(x.name for x in copies),"Head-only object proof failed")
for other in list(bpy.data.scenes):
 if other!=scene:bpy.data.scenes.remove(other)
lo=[min(v[a]for v in allV)for a in range(3)];hi=[max(v[a]for v in allV)for a in range(3)];center=Vector([(a+b)*.5 for a,b in zip(lo,hi)]);scale=max(b-a for a,b in zip(lo,hi))*1.24
scene.world=bpy.data.worlds.new("HeadOnlyNeutral");scene.world.color=(.18,.18,.18)
for label,az in (("front",0),("quarter",45),("profile",90),("rear",180)):
 d=bpy.data.cameras.new("Konserwa_"+label);c=bpy.data.objects.new("Konserwa_"+label,d);scene.collection.objects.link(c);a=math.radians(az)
 c.location=center+Vector((math.sin(a),-math.cos(a),0))*1.5;c.rotation_euler=(center-c.location).to_track_quat("-Z","Y").to_euler();d.type="ORTHO";d.ortho_scale=scale;d.clip_start=.01;d.clip_end=10
scene.camera=scene.objects["Konserwa_front"]
scene.render.engine="BLENDER_WORKBENCH";scene.render.resolution_x=scene.render.resolution_y=720;scene.render.resolution_percentage=100;scene.render.image_settings.file_format="PNG";scene.render.film_transparent=False
sh=scene.display.shading;sh.light="STUDIO";sh.color_type="MATERIAL";sh.show_cavity=False;sh.show_shadows=True;sh.show_object_outline=False;sh.background_type="WORLD";scene.display.render_aa="8"
target=out/"Konserwa-CC0-ActualHead-REFERENCE-ONLY.blend";bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)
doc={"kind":"actual_konserwa_cc0_anime_woman_head_only_reference","source_sha256":before,"source_metadata_sha256":sha(metadata),"actual_source_unchanged":sha(source)==before,"private_head_only_source_sha256":sha(target),"head_only_mesh_objects":len(copies),"head_only_body_geometry_absent":True,"actual_head_objects":rows,"actual_head_neck_body_boundary_diagnostic":seam,"head_extent":[b-a for a,b in zip(lo,hi)],"reference_only":True,"runtime_or_art_accepted":False}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps({"head_only_meshes":len(copies),"head_extent":doc["head_extent"],"roles":[[x["source_object"],x["raw_geometry"]["vertices"],x["actual_evaluated_geometry"]["vertices"],x["actual_evaluated_geometry"]["components"],x["actual_evaluated_geometry"]["boundary_edges"],x["actual_materials"]]for x in rows],"seam":seam},indent=2))
