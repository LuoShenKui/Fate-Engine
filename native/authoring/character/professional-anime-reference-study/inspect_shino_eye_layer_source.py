"""Read-only exact official clothed Shino VRM benchmark.
Analyze actual Face material layers and topology, no apparel removal/source edit.
No external mesh/texture bytes output. This is stylized-reference evidence only.
"""
import bpy,sys,json,hashlib,struct,math
from pathlib import Path
from collections import Counter,defaultdict
from mathutils.kdtree import KDTree
source,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
 if not ok:raise ValueError(msg)
before=sha(source);need(before=="1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5","Exact pinned VRoid CC0 asset required")
raw=source.read_bytes();n=struct.unpack_from("<I",raw,12)[0];g=json.loads(raw[20:20+n]);vrm=g["extensions"]["VRM"]
need(vrm["meta"]["licenseName"]=="CC0","Source declared license mismatch")
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=str(source),merge_vertices=False)
s=bpy.context.scene;original_names={n.get("name")for n in g["nodes"]if "mesh"in n};objs=[o for o in s.objects if o.type=="MESH"and o.name in original_names];need({o.name for o in objs}=={"Face","Body","Hair001"},"Original clothed mesh names changed")
for o in s.objects:
 if o.type=="ARMATURE":o.data.pose_position="REST"
for o in objs:
 if o.data.shape_keys:
  for k in o.data.shape_keys.key_blocks[1:]:k.value=0
bpy.context.view_layer.update();o=s.objects["Face"];m=o.data;V=[o.matrix_world@v.co for v in m.shape_keys.key_blocks[0].data];roles=defaultdict(list);points=defaultdict(set)
for p in m.polygons:
 name=o.material_slots[p.material_index].material.name;roles[name].append(list(p.vertices));points[name].update(p.vertices)
def bbox(Q):
 return [[min(V[i][a]for i in Q)for a in range(3)],[max(V[i][a]for i in Q)for a in range(3)]]if Q else None
def geom(qs):
 pos=lambda i:tuple(round(x*1e5)for x in V[i]);adj=defaultdict(set);ec=Counter()
 for f in qs:
  t=[pos(i)for i in f]
  for a,b in zip(t,t[1:]+t[:1]):
   if a==b:continue
   adj[a].add(b);adj[b].add(a);ec[tuple(sorted((a,b)))]+=1
 U=set(adj);C=[]
 while U:
  a=U.pop();q={a};queue=[a]
  while queue:
   a=queue.pop()
   for v in adj[a]&U:U.remove(v);q.add(v);queue.append(v)
  C.append(q)
 boundary=defaultdict(set)
 for (a,b),c in ec.items():
  if c==1:boundary[a].add(b);boundary[b].add(a)
 U=set(boundary);loops=[]
 while U:
  a=U.pop();q={a};queue=[a]
  while queue:
   a=queue.pop()
   for v in boundary[a]&U:U.remove(v);q.add(v);queue.append(v)
  loops.append({"vertices":len(q),"closed_ring":all(len(boundary[i])==2 for i in q),"bbox":[[min(v[a]for v in q)/1e5 for a in range(3)],[max(v[a]for v in q)/1e5 for a in range(3)]]})
 return {"position_weld_vertices_10um":len(adj),"connected_components":len(C),"component_vertex_counts":sorted(map(len,C),reverse=True),"boundary_edges":sum(c==1 for c in ec.values()),"nonmanifold_edges":sum(c>2 for c in ec.values()),"boundary_loops":sorted(loops,key=lambda d:-d["vertices"])}
metadata={m["name"]:m for m in g["materials"]}
matprops={m["name"]:m for m in vrm["materialProperties"]};layer=[]
for name,Q in points.items():
 gl=metadata[name];p=matprops[name];t=gl["pbrMetallicRoughness"]["baseColorTexture"]["index"];img=g["images"][g["textures"][t]["source"]]
 rec={"material":name,"faces":len(roles[name]),"raw_vertices":len(Q),"actual_bbox":bbox(Q),"actual_role_topology":geom(roles[name]),"glTF_alpha_mode":gl.get("alphaMode","OPAQUE"),"glTF_unlit":"KHR_materials_unlit"in gl.get("extensions",{}),"base_color_texture_index":t,"base_color_image_mime":img.get("mimeType"),"base_color_image_bufferView":img.get("bufferView"),"source_mtoon_shader":p.get("shader"),"source_mtoon_flags":{k:v for k,v in p.get("floatProperties",{}).items()if k in ("_BlendMode","_ZWrite","_CullMode","_Cutoff","_ShadeShift","_ShadeToony","_OutlineWidth")}}
 eyes={}
 if any(x in name for x in ("EyeWhite","EyeIris","EyeHighlight","FaceEyeline","FaceEyelash","FaceBrow","EyeExtra")):
  for side,sign in (("R",1),("L",-1)):
   q={i for i in Q if V[i].x*sign>0}
   if q:
    lo,hi=bbox(q);ext=[b-a for a,b in zip(lo,hi)];eyes[side]={"raw_vertices":len(q),"bbox":[lo,hi],"extent":ext,"projected_width_to_height":ext[0]/ext[2]if ext[2]>1e-8 else None,"forward_depth_over_width":ext[1]/ext[0]if ext[0]>1e-8 else None}
  rec["bilateral_layer_extent"]=eyes
 layer.append(rec)
# Actual relative iris/highlight geometry witness (no texture content output).
iris=points["F00_000_00_EyeIris_00_EYE"];high=points["F00_000_00_EyeHighlight_00_EYE"]
kd=KDTree(len(iris));ids=sorted(iris)
for i,j in enumerate(ids):kd.insert(V[j],i)
kd.balance();distance=[kd.find(V[i])[2]for i in high]
report={"kind":"actual_shino_clothed_vroid_eye_layer_source_study","source_sha256":before,"source_unchanged":sha(source)==before,"vrm_meta_title":vrm["meta"].get("title"),"vrm_meta_license":vrm["meta"]["licenseName"],"source_generator":g["asset"].get("generator"),"vrm_exporter":vrm.get("exporterVersion"),"source_meshes":[{"object":o.name,"vertices":len(o.data.vertices),"faces":len(o.data.polygons),"materials":[x.material.name if x.material else None for x in o.material_slots]}for o in objs],"original_clothing_kept_intact":True,"actual_face_material_layers":layer,"actual_highlight_to_iris_nearest_distance_m":{"min":min(distance),"max":max(distance),"mean":sum(distance)/len(distance)},"asset_role":"third_party_reference_only","native_or_art_accepted":False}
(out/"receipt.json").write_text(json.dumps(report,indent=2));print(json.dumps({k:report[k]for k in ("source_sha256","vrm_meta_title","vrm_meta_license","source_meshes","actual_highlight_to_iris_nearest_distance_m")},indent=2))
