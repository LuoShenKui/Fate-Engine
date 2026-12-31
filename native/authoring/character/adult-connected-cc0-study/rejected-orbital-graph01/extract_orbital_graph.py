"""Actual CC0 source topology graph, local orbital/eye contact witness.
No private reference, no source edits. Raw vertex rows stay study-private.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from collections import defaultdict,Counter
from mathutils import Vector
from mathutils.bvhtree import BVHTree
args=sys.argv[sys.argv.index("--")+1:];real,out=map(Path,args[:2]);stylized=Path(args[2]) if len(args)>2 else None;out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(doc):return hashlib.sha256(json.dumps(doc,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def source_record(path,body_name,eye_names):
 bpy.ops.wm.open_mainfile(filepath=str(path),use_scripts=False)
 body=bpy.data.objects[body_name];M=body.matrix_world.inverted();m=body.data
 V=[v.co.copy()for v in m.vertices];F=[tuple(p.vertices)for p in m.polygons];E=[tuple(e.vertices)for e in m.edges]
 adj=defaultdict(set);edgefaces=defaultdict(list)
 for a,b in E:adj[a].add(b);adj[b].add(a)
 for k,q in enumerate(F):
  for a,b in zip(q,q[1:]+q[:1]):edgefaces[tuple(sorted((a,b)))].append(k)
 T=[];tri_to_f=[]
 for k,q in enumerate(F):
  for j in range(1,len(q)-1):T.append((q[0],q[j],q[j+1]));tri_to_f.append(k)
 tree=BVHTree.FromPolygons(V,T,all_triangles=True)
 orbits={}
 for name in eye_names:
  eo=bpy.data.objects[name];X=M@eo.matrix_world;ev=[X@v.co for v in eo.data.vertices];et=[]
  for f in eo.data.polygons:
   q=tuple(f.vertices);et.extend((q[0],q[j],q[j+1])for j in range(1,len(q)-1))
  center=Vector([(min(p[i]for p in ev)+max(p[i]for p in ev))*.5 for i in range(3)])
  diameter=max(p.x for p in ev)-min(p.x for p in ev)
  e_tree=BVHTree.FromPolygons(ev,et,all_triangles=True);hits=tree.overlap(e_tree)
  contact_faces=sorted({tri_to_f[i]for i,j in hits});contact_verts=sorted({idx for i in contact_faces for idx in F[i]})
  # Actual front-local orbital support neighborhood. No inferred rim label;
  # inspect actual graph and choose real connected cycles separately.
  roi={i for i,p in enumerate(V) if abs(p.x-center.x)<=diameter*1.75 and abs(p.z-center.z)<=diameter*1.45 and p.y<=center.y+diameter*.62}
  roi|=set(contact_verts)
  rows=[]
  for i in sorted(roi):
   p=V[i];d=p-center;near,n,_,dist=e_tree.find_nearest(p)
   front,fn,fi,fd=tree.ray_cast(Vector((p.x,center.y-diameter*4,p.z)),Vector((0,1,0)),diameter*6)
   rows.append({"id":i,"relative":list(d),"position":list(p),"normalized":list(d/diameter),"normal":list(m.vertices[i].normal),"valence":len(adj[i]),"adjacent":sorted(adj[i]),"in_contact_faces":i in contact_verts,"eye_surface_distance":dist,"eye_surface_signed_distance":(p-near).dot(n),"front_ray_visibility_depth_m":abs(front.y-p.y)if front is not None else None})
  fset=[k for k,q in enumerate(F)if all(i in roi for i in q)]
  orbits[name]={"center":list(center),"eye_diameter_m":diameter,"eye_vertices_body_local":[list(x)for x in ev],"eye_triangles":[list(t)for t in et],"contact_triangle_pairs":len(hits),"contact_face_ids":contact_faces,"contact_vertex_ids":contact_verts,"roi_vertices":rows,"roi_edges":[[a,b]for a,b in E if a in roi and b in roi],"roi_faces":[{"id":i,"vertices":list(F[i])}for i in fset]}
 return {"body_source":body_name,"source_sha256":sha(path),"body_topology_sha256":digest({"vertices":[list(v)for v in V],"faces":[list(f)for f in F]}),"vertices":[list(v)for v in V],"edges":[list(e)for e in E],"faces":[list(f)for f in F],"orbits":orbits}
r=source_record(real,"Fate_Artist_CC0_Adult_ConnectedBody_Draft",["Fate_Artist_CC0_Eye_L_Draft","Fate_Artist_CC0_Eye_R_Draft"])
sources=[("realistic",r)]
if stylized:sources.append(("stylized",source_record(stylized,"GEO-body_female_stylized",["GEO-body_female_stylized.eye.L","GEO-body_female_stylized.eye.R"])))
for k,v in sources:
 (out/(k+"-private-orbital-graph.json")).write_text(json.dumps(v))
 print(k,[(n,len(x["roi_vertices"]),len(x["roi_edges"]),len(x["contact_vertex_ids"]))for n,x in v["orbits"].items()])
