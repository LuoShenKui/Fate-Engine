"""Private isolated actual author CC0 head-only visual/topology reference.
Original source unchanged; no torso/body objects imported; no source scripts.
Not a rigged Fate character or licensed production asset adoption.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from collections import Counter,defaultdict
from mathutils import Vector
source,source_metadata,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def need(ok,msg):
 if not ok:raise ValueError(msg)
before=sha(source);r=json.loads(source_metadata.read_text());need(before==r["source_sha256"],"Exact source provenance")
bpy.ops.wm.read_factory_settings(use_empty=True)
with bpy.data.libraries.load(str(source),link=False)as(src,dst):
 need("head"in src.objects,"Exact head-only author object missing");dst.objects=["head"]
o=dst.objects[0];need(o is not None and o.type=="MESH"and o.name=="head","Exact head object mismatch");bpy.context.scene.collection.objects.link(o);bpy.context.view_layer.update()
m=o.data;V=[o.matrix_world@v.co for v in m.vertices];F=[tuple(p.vertices)for p in m.polygons]
need(len(V)==13256 and len(F)==13136 and all(len(f)==4 for f in F),"Actual head source changed")
need(len(bpy.context.scene.objects)==1 and m.shape_keys is None and len(o.modifiers)==0,"Unexpected imported geometry or shape")
geometry_digest=digest({"vertices":[list(v.co)for v in m.vertices],"faces":[list(f)for f in F]})
adj=[set()for _ in V];edges=Counter()
for q in F:
 for a,b in zip(q,q[1:]+q[:1]):
  adj[a].add(b);adj[b].add(a);edges[tuple(sorted((a,b)))]+=1
U=set(range(len(V)));comps=[]
while U:
 x=U.pop();q={x};queue=[x]
 while queue:
  a=queue.pop()
  for b in adj[a]&U:U.remove(b);q.add(b);queue.append(b)
 comps.append(q)
comps=sorted(comps,key=lambda q:(-len(q),min(q)));owner={i:k for k,q in enumerate(comps)for i in q};Fcount=Counter(owner[q[0]]for q in F);Ecount=Counter();boundary=Counter();nonmanifold=Counter();valence=defaultdict(Counter)
for i,a in enumerate(adj):valence[owner[i]][len(a)]+=1
for (a,b),n in edges.items():
 need(owner[a]==owner[b],"Source component edge mismatch");Ecount[owner[a]]+=1;boundary[owner[a]]+=n==1;nonmanifold[owner[a]]+=n>2
def bbox(q):return [[min(V[i][a]for i in q)for a in range(3)],[max(V[i][a]for i in q)for a in range(3)]]
rows=[{"component":k,"vertices":len(q),"faces":Fcount[k],"edges":Ecount[k],"boundary_edges":boundary[k],"nonmanifold_edges":nonmanifold[k],"valence_counts":dict(valence[k]),"bbox":bbox(q),"vertex_ids_sha256":digest(sorted(q))}for k,q in enumerate(comps)]
# Original author data immutable. Separate private study with only source
# head and manually arranged matched camera references. No body geometry.
o.name="JumpJun_CC0_ActualHead_Reference";o["reference_only"]=True;o["source_object_name"]="head"
o["source_license"]="CC0 via Jump! Jun 3D author video and exact public Drive share"
s=bpy.context.scene;s.world=bpy.data.worlds.new("ReferenceNeutral");s.world.color=(.18,.18,.18)
lo,hi=bbox(set(range(len(V))));center=Vector([(a+b)*.5 for a,b in zip(lo,hi)]);scale=max(b-a for a,b in zip(lo,hi))*1.22
cameras=[]
for label,az in (("front",0),("quarter",45),("profile",90),("rear",180)):
 data=bpy.data.cameras.new("JumpJun_"+label);cam=bpy.data.objects.new("JumpJun_"+label,data);s.collection.objects.link(cam)
 a=math.radians(az);cam.location=center+Vector((math.sin(a),-math.cos(a),0))*1.2;cam.rotation_euler=(center-cam.location).to_track_quat("-Z","Y").to_euler();data.type="ORTHO";data.ortho_scale=scale;data.clip_start=.01;data.clip_end=10
 cameras.append({"view":label,"name":cam.name,"ortho_scale":scale,"matrix_world":[list(x)for x in cam.matrix_world]})
s.camera=bpy.data.objects["JumpJun_front"];bpy.context.view_layer.update()
s.render.engine="BLENDER_WORKBENCH";s.render.resolution_x=s.render.resolution_y=720;s.render.resolution_percentage=100;s.render.image_settings.file_format="PNG";s.render.film_transparent=False
sh=s.display.shading;sh.light="STUDIO";sh.color_type="SINGLE";sh.single_color=(.64,.62,.60);sh.show_cavity=False;sh.show_shadows=True;sh.show_object_outline=False;sh.background_type="WORLD";s.display.render_aa="8"
# Keep author source polygon smoothing, original one material. No texture or
# geometry repair and no pretend eye object inserted.
doc={"kind":"actual_jumpjun_cc0_head_only_reference","source_sha256":before,"source_metadata_sha256":sha(source_metadata),"actual_geometry_digest":geometry_digest,"source_unchanged":sha(source)==before,"polygon_type":"all quads","head_vertices":len(V),"head_faces":len(F),"connected_components":len(comps),"closed_edge_manifold_components":sum(not boundary[k]and not nonmanifold[k]for k in range(len(comps))),"component_metrics":rows,"actual_material_names":[m.name if m else None for m in o.data.materials],"actual_material_count":len(o.data.materials),"source_smooth_polygons":sum(p.use_smooth for p in m.polygons),"source_separate_eye_objects":0,"source_shape_keys":0,"source_modifiers":0,"only_imported_mesh_name":o.name,"body_images_rendered":False,"head_bbox":bbox(set(range(len(V)))),"head_extents":[hi[a]-lo[a]for a in range(3)],"camera_views":cameras,"reference_only":True,"native_accepted":False}
target=out/"JumpJun-CC0-ActualHead-REFERENCE-ONLY.blend";bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True);doc["private_head_only_source_sha256"]=sha(target)
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps({k:doc[k]for k in ("head_vertices","head_faces","connected_components","closed_edge_manifold_components","head_extents","source_smooth_polygons","private_head_only_source_sha256")},indent=2))
