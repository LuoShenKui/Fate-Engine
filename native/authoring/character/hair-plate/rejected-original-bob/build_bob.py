"""Original private fitting source, explicit independently authored editable artist paths.
No automatic acceptance. On failure, retain raw actual source geometry only as rejected diagnostic."""
import bpy,sys,math,json,hashlib
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from pathlib import Path
here=Path(__file__).parent;sys.path.insert(0,str(here.parent/'native/authoring/character/hair-plate'))
import fate_hair_plate as hp
source,recipe,out=map(Path,sys.argv[sys.argv.index('--')+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
hp.register();bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)
s=bpy.context.scene;dg=bpy.context.evaluated_depsgraph_get()
oldhair=[o for o in s.objects if o.type=="MESH" and any(k in o.name for k in ("Fate_BackLock_","Fate_SideLock_","Fate_Fringe_"))]
origcap=s.objects["Fate_Hair_Cap_Original"];e=origcap.evaluated_get(dg);m=bpy.data.meshes.new_from_object(e,depsgraph=dg)
m.transform(e.matrix_world);scalp=bpy.data.objects.new("Private_Original_Neutral_Scalp_Fitting_Witness",m);s.collection.objects.link(scalp)
scalp.hide_render=True;scalp.hide_set(True);s.fate_hair_scalp=scalp;s.fate_hair_root_tolerance=.006
v,t,scalp_sha=hp.mesh_snapshot(scalp);tree=BVHTree.FromPolygons(v,t,all_triangles=True)
roles={}
for role,color in (("HairBase",(.135,.070,.065,1)),("HairDetail",(.155,.079,.075,1))):
 mat=bpy.data.materials.new("Draft_"+role);mat.diffuse_color=color;mat["FateHairRole"]=role;roles[role]=mat
layout=json.loads(recipe.read_text());guides=[]
for g in layout["guides"]:
 az,alt=map(math.radians,g["root"]);d=Vector((math.sin(az)*math.cos(alt),-math.cos(az)*math.cos(alt),math.sin(alt)))
 root,normal,idx,dist=tree.ray_cast(Vector((0,0,1.59))+d*.4,-d,.4);assert root is not None,g["name"]
 points=[root]+[Vector(x)for x in g["points"]];assert len(points)==len(g["radius"])==len(g["tilt"])
 data=bpy.data.curves.new("Artist_"+g["name"],"CURVE");data.dimensions="3D";spl=data.splines.new("BEZIER");spl.bezier_points.add(len(points)-1)
 for i,k in enumerate(spl.bezier_points):
  if i==0:
   # Artist path departure tangent plus explicit outward scalp lift; no later auto fitting.
   tangent=((points[1]-root).normalized()+normal*.75).normalized()
  elif i==len(points)-1:tangent=(points[i]-points[i-1]).normalized()
  else:tangent=((points[i]-points[i-1]).normalized()+(points[i+1]-points[i]).normalized()).normalized()
  before=(points[i]-points[i-1]).length if i else (points[1]-root).length
  after=(points[i+1]-points[i]).length if i<len(points)-1 else before
  k.co=points[i];k.handle_left_type="FREE";k.handle_right_type="FREE"
  k.handle_left=k.co-tangent*before*.27;k.handle_right=k.co+tangent*after*.27;k.radius=g["radius"][i];k.tilt=g["tilt"][i]
 o=bpy.data.objects.new("Artist_"+g["name"],data);s.collection.objects.link(o);o[hp.SOURCE]=hp.VERSION;p=o.fate_hair_plate
 p.role=g["role"];p.material=roles[g["role"]];p.width_m=g["width"];p.camber_ratio=g["camber"]
 p.root_axis=normal.cross((spl.bezier_points[0].handle_right-root).normalized()).normalized();p.subdivisions=12
 guides.append(o)
bpy.context.view_layer.update()
# Independent exact source geometry diagnosis, not a replacement of strict gate.
# Neutral scalp roots, non-adjacent self, nonroot scalp, every cross-plate and nearby original role intersections.
raw=[];rows=[]
new_meshes=[]
for o in sorted(guides,key=lambda x:x.name):
 d,v,f,uv,seams=hp.make_plate(o);tri=hp.triangle_list(f);bvh=BVHTree.FromPolygons(v,tri,all_triangles=True)
 gap=max(tree.find_nearest(x)[3]for x in v[:5]);self_hits={(i,j)for i,j in bvh.overlap(bvh)if i<j and not (set(tri[i])&set(tri[j]))}
 scalp_hits=[(i,j)for i,j in bvh.overlap(tree)if i//8>0]
 row={"name":o.name,"source":d,"root_gap_m":gap,"self_pairs":len(self_hits),"nonroot_scalp_pairs":len(scalp_hits),"face_contacts":{},"silhouette":hp.projections(v)}
 rows.append(row);raw.append((d,v,f,uv,seams,bvh,row))
for d,v,f,uv,seams,bvh,row in raw:
 for other in s.objects:
  if other==scalp or other==origcap or other in oldhair or other.type!="MESH" or not (other.name.startswith("Fate_Head") or other.name.startswith(("Fate_Eye","Fate_Upper","Fate_Lower","Fate_Brow","Fate_Ear","Fate_Neck","Fate_BaseBody","Fate_Original_Collar"))):continue
  ev=other.evaluated_get(dg);mm=ev.to_mesh();mm.calc_loop_triangles();vv=[ev.matrix_world@x.co for x in mm.vertices];tt=[tuple(x.vertices)for x in mm.loop_triangles]
  if tt:
   hit=bvh.overlap(BVHTree.FromPolygons(vv,tt,all_triangles=True));count=sum(1 for i,j in hit if i//8>0)
   if count:row["face_contacts"][other.name]=count
  ev.to_mesh_clear()
pairs=[]
for i,a in enumerate(raw):
 for b in raw[i+1:]:
  count=len(a[5].overlap(b[5]))
  if count:pairs.append([a[0]["name"],b[0]["name"],count])
try:
 preview=hp.build_preview(s,guides,s.collection);strict=hp.review(s,preview);status="SOURCE_ONLY_PASS"
except ValueError as err:
 strict={"error":str(err)};status="REJECTED_SOURCE_GATE"
 # Keep actual raw geometry for visual diagnosis, visibly identified as rejected.
 # Do not call it a preview or write hp audit witness hashes.
 v,f,uv,seams,mi,mats=hp.assemble(raw)
 mesh=bpy.data.meshes.new("REJECTED_Actual_Artist_Plates")
 mesh.from_pydata(v,[],f);mesh.update()
 for mat in mats:mesh.materials.append(mat)
 lay=mesh.uv_layers.new(name="Rejected_Diagnostic_UV")
 for p,i in zip(mesh.polygons,mi):
  p.material_index=i
  for li in p.loop_indices:lay.data[li].uv=uv[mesh.loops[li].vertex_index]
 for edge in mesh.edges:edge.use_seam=tuple(sorted(edge.vertices))in seams
 preview=bpy.data.objects.new("REJECTED_Actual_Artist_Plates",mesh);s.collection.objects.link(preview)
 preview["review_status"]="REJECTED_DIAGNOSTIC_ONLY"
if any(x["face_contacts"] for x in rows): status="REJECTED_ORIGINAL_NEIGHBOR_CONTACT"
for o in oldhair:o.hide_render=True;o.hide_set(True)
for o in guides:o.hide_render=True;o.hide_set(True)
s.camera=None
for ob in bpy.context.selected_objects:ob.select_set(False)
preview.select_set(True);bpy.context.view_layer.objects.active=preview
receipt={"kind":"original_artist_hair_plate_layout_diagnostic","status":status,"source_sha256":sha(source),"recipe_sha256":sha(recipe),"scalp_sha256":scalp_sha,"roles":rows,"inter_plate_pairs":pairs,"strict_tool":strict,"visual_accepted":False,"runtime_accepted":False,"source_unchanged":True}
bpy.ops.wm.save_as_mainfile(filepath=str(out/"private-editable-bob.blend"),compress=True)
receipt["private_blend_sha256"]=sha(out/"private-editable-bob.blend")
(out/"receipt.json").write_text(json.dumps(receipt,indent=2))
print("BOB",status,"root max",max(r["root_gap_m"] for r in rows),"self",sum(r["self_pairs"]for r in rows),"scalp",sum(r["nonroot_scalp_pairs"]for r in rows),"cross",pairs,"face-neighbor",[(r["name"],r["face_contacts"]) for r in rows if r["face_contacts"]],strict)
