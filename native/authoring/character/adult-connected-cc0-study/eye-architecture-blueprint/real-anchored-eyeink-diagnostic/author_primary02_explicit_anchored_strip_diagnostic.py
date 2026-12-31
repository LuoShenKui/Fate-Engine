"""One exact approved artist-directed real source strip technical diagnostic.
Immutable actual fixed S1 source, previous original raw/curved eye assets.
Explicit selected triangle barycentric and directed margin controls only.
No global projection/nearest, skin modification, pose, render, signing,
fallback or geometry parameter loop.
"""
import bpy,sys,json,hashlib,struct,zlib
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
import numpy as np
fixed,fix_receipt,cold_receipt,station,plan,raw_original,old_eye,old_eye_receipt,canonical,out=map(Path,sys.argv[sys.argv.index("--")+1:])
sys.path.insert(0,str(canonical))
import fate_artist_eye_ink_attachment as I
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
EXPECTED_FIXED="50e2dba827b27854ee26c596d7c21e7b17fcd7fe34f193a2c118b065ce332ce3"
EXPECTED_PLAN="1ccd12b0db0d769c407a05ab64542f88d8f3a8a5fea1955d0b3783a39aa13223"
EXPECTED_WITNESS="87e3b454ecc9d2d97553c3242c072337d09a3aa1630518cec7adb95dedd929e8"
EXPECTED_RAW="19412a00e16089b66693aabe66a16edcccc43464d617102c262014600b9bf206"
EXPECTED_OLD_EYE="ccc0f79ee19507b04e8d8e15ddf59a32cce99e9ff0cbb5f170d9c72ee6289da7"
MODULE="a9bed648975a4e7926336d21328bf1983da7a1474c7e930cf794cf058256b84c"
need=I.need;canon=I.canonical
need(sha(fixed)==EXPECTED_FIXED and sha(plan)==EXPECTED_PLAN and sha(station)==EXPECTED_WITNESS and sha(raw_original)==EXPECTED_RAW and sha(old_eye)==EXPECTED_OLD_EYE and sha(canonical/"fate_artist_eye_ink_attachment.py")==MODULE,"Exact approved authoring inputs required")
F=json.loads(fix_receipt.read_text());C=json.loads(cold_receipt.read_text());W=json.loads(station.read_text());P=json.loads(plan.read_text());E=json.loads(old_eye_receipt.read_text())
need(F["fixed_source_sha256"]==C["fixed_source_sha256"]==P["exact_fixed_skin_source_sha256"]==EXPECTED_FIXED and sha(fix_receipt)==P["exact_actual_source_receipt_sha256"] and sha(cold_receipt)==P["exact_cold_source_receipt_sha256"] and P["private_actual_station_witness_sha256"]==EXPECTED_WITNESS and E["candidate_sha256"]==EXPECTED_OLD_EYE and E["source_sha256"]==EXPECTED_RAW,"Source receipts or actual reviewed plan mismatch")
out.mkdir(exist_ok=False);bpy.ops.wm.open_mainfile(filepath=str(fixed.resolve()),use_scripts=False);s=bpy.context.scene;skin=s.objects[W["fixed_object"]]
need([o.name for o in s.objects if o.type=="MESH"]==[skin.name]and skin.get("fate_eyeink_fixed_neutral_draft_only")and not skin.get("fate_art_staged"),"Exact immutable fixed skin-only owner required")
skin_before=I.snapshot(skin);source_world=lambda o:[list(o.matrix_world@v.co)for v in o.data.vertices]
need(canon(source_world(skin))==F["actual_fixed_neutral_geometry"]["actual_world_vertex_rows_sha256"],"Fixed source actual world geometry changed")
# Exact old source assets are read-only appended as temporary collision
# witnesses, then removed before source save. No source geometry copied
# into the result other than the approved fixed owner; no eyes added.
def append_objects(path,names):
 with bpy.data.libraries.load(str(path.resolve()),link=False)as(d,target):
  need(all(n in d.objects for n in names),"Exact authorized collision source object missing")
  target.objects=names.copy()
 need(all(o is not None for o in target.objects),"Source append failed")
 for o in target.objects:temp.objects.link(o)
 bpy.context.view_layer.update();return list(target.objects)
def tree(obj,mesh=None):
 m=mesh or obj.data;m.calc_loop_triangles();V=[obj.matrix_world@v.co for v in m.vertices];T=[tuple(q.vertices)for q in m.loop_triangles];return BVHTree.FromPolygons(V,T,all_triangles=True),T,V
def source_geom_receipt(obj):
 B,T,V=tree(obj);return {"object":obj.name,"actual_triangles":len(T),"actual_vertices":len(V),"actual_world_vertices_sha256":canon([list(v)for v in V]),"actual_loop_triangles_sha256":canon(T),"world_matrix":[list(r)for r in obj.matrix_world]},B
before_append={"mesh":{m.as_pointer()for m in bpy.data.meshes},"material":{m.as_pointer()for m in bpy.data.materials},"image":{m.as_pointer()for m in bpy.data.images}}
temp=bpy.data.collections.new("Transient exact authorized collision-only comparison");s.collection.children.link(temp)
raw_obj=append_objects(raw_original,["Fate_Artist_CC0_MaturePrimary02Retopo_SkinDraft"])[0]
raw_rec,raw_tree=source_geom_receipt(raw_obj);need(raw_rec["actual_world_vertices_sha256"]==F["actual_raw_original_geometry_separate"]["actual_world_vertex_rows_sha256"] and raw_rec["actual_triangles"]==20820,"Original raw geometry collision witness changed")
eyes=append_objects(old_eye,["Fate_Primary02_CurvedSclera_L","Fate_Primary02_CurvedIrisMask_L","Fate_Primary02_CurvedSclera_R","Fate_Primary02_CurvedIrisMask_R"])
eye_data={};obstacle_trees={"immutable_original_raw_skin":raw_tree}
for key,o in zip(("old_sclera_L","old_iris_L","old_sclera_R","old_iris_R"),eyes):
 rec,B=source_geom_receipt(o);eye_data[key]=rec;obstacle_trees[key]=B
# Track only the comparison datablocks actually appended into this
# working scene. Remove them after the collision check (including orphan
# packed images), never alter existing fixed owner/new artist data.
comparison_blocks={"mesh":[m for m in bpy.data.meshes if m.as_pointer()not in before_append["mesh"]],"material":[m for m in bpy.data.materials if m.as_pointer()not in before_append["material"]],"image":[m for m in bpy.data.images if m.as_pointer()not in before_append["image"]]}
# Actual source alpha is a simple newly authored technical strip map,
# no borrowed pixels. Actual material/alpha rendering not yet reviewed.
def png(path,img):
 h,w,_=img.shape
 def c(k,d):return struct.pack(">I",len(d))+k+d+struct.pack(">I",zlib.crc32(k+d)&0xffffffff)
 raw=b"".join(b"\0"+q.tobytes()for q in img[::-1]);path.write_bytes(b"\x89PNG\r\n\x1a\n"+c(b"IHDR",struct.pack(">IIBBBBB",w,h,8,6,0,0,0))+c(b"sRGB",b"\0")+c(b"IDAT",zlib.compress(raw,9))+c(b"IEND",b""))
def smooth(a,b,x):
 q=np.clip((x-a)/(b-a),0,1);return q*q*(3-2*q)
def ink_material(side):
 u,v=np.meshgrid((np.arange(256)+.5)/256,(np.arange(64)+.5)/64)
 alpha=smooth(0,.055,u)*(1-smooth(.94,1.,u))*smooth(.025,.14,v)*(1-smooth(.86,.975,v));rgba=np.empty((*alpha.shape,4),np.uint8);rgba[:,:,:3]=[43,28,39];rgba[:,:,3]=np.rint(alpha*255).astype(np.uint8)
 p=out/("authored-technical-ink-"+side+".png");png(p,rgba);im=bpy.data.images.load(str(p.resolve()),check_existing=False);im.colorspace_settings.name="sRGB";im.pack()
 mat=bpy.data.materials.new("Fate_ActualAnchoredEyeInk_DRAFT_"+side);mat.use_nodes=True;mat.surface_render_method="BLENDED";bs=next(q for q in mat.node_tree.nodes if q.type=="BSDF_PRINCIPLED");bs.inputs["Roughness"].default_value=.83;bs.inputs["Specular IOR Level"].default_value=.08
 tex=mat.node_tree.nodes.new("ShaderNodeTexImage");tex.image=im;mat.node_tree.links.new(tex.outputs["Color"],bs.inputs["Base Color"]);mat.node_tree.links.new(tex.outputs["Alpha"],bs.inputs["Alpha"]);mat.node_tree.nodes.active=tex;mat.diffuse_color=(.12,.07,.10,1.)
 pck=bytes(im.packed_file.data);need(sha(p)==hashlib.sha256(pck).hexdigest()and rgba[:,:,3].min()==0 and rgba[:,:,3].max()==255,"Actual original technical ink alpha bytes not exact")
 return mat,{"original_packed_rgba_sha256":sha(p),"actual_image_size":[256,64],"actual_nonconstant_alpha_minmax":[int(rgba[:,:,3].min()),int(rgba[:,:,3].max())],"direct_Base_Color_and_Alpha_node_graph":True,"native_alpha_render_verified":False,"art_accepted":False}
def control(c):
 # Use the exact approved actual triangle/corner/edge rows. Compute
 # authored points from explicit selected cursor/edge coordinates, then
 # canonical attachment independently rederives and verifies.
 kind=c["kind"];fi=c["actual_fixed_triangle_ID"]if kind=="SKIN"else c["actual_fixed_exterior_triangle"]
 tri,vs,n=I.triangle(skin,fi);ids=tri["ordered_vertices"];V={i:v for i,v in zip(ids,vs)}
 h=c["positive_normal_lift_m"];need(I.LIFT_MIN<=h<=I.LIFT_MAX,"Approved lift out of canonical bounds")
 if kind=="SKIN":
  need(ids==c["ordered_fixed_triangle_vertices"],"Approved actual ordered triangle IDs changed")
  w=c["ordered_barycentric_weights"];need(len(w)==3 and all(I.BARY_MIN<x<1-I.BARY_MIN for x in w)and abs(sum(w)-1)<1e-12,"Approved exact barycentric invalid")
  cursor=sum((v*x for v,x in zip(vs,w)),Vector());point=cursor+n*h;me=None
 else:
  me=c["actual_fixed_directed_edge"];A=V[me[0]];B=V[me[1]];t=c["actual_edge_t"];d=c["margin_overhang_m"];e=B-A;need(I.BARY_MIN<t<1-I.BARY_MIN and 0<d<=min(I.MARGIN_MAX,e.length*.5),"Exact approved directed margin/taper exceeds guard")
  cursor=A+t*e;T=e.normalized();third=next(k for k in ids if k not in me);m=V[third]-cursor;m-=T*m.dot(T)+n*m.dot(n);need(m.length>1e-7,"Explicit actual margin tangent degenerate");m=-m.normalized();point=cursor+n*h+m*d
 return point,list(cursor),kind,fi,me
def strip_source(side,b,controls):
 # Fixed explicitly chosen artist station topology and independent UV0.
 data=[control(st[k])for st in controls for k in ("margin","center","outer")]
 points=[q[0]for q in data];need(len(points)==24,"Approved 8x3 strip source rows changed")
 faces=[(i*3+j,(i+1)*3+j,(i+1)*3+j+1,i*3+j+1)for i in range(7)for j in range(2)]
 if side=="R":faces=[tuple(reversed(q))for q in faces]
 name="Fate_ActualS1_AnchoredEyeInk_DRAFT_"+side;m=bpy.data.meshes.new(name);m.from_pydata([list(q)for q in points],[],faces);m.update();o=bpy.data.objects.new(name,m);s.collection.objects.link(o);bpy.context.view_layer.update()
 o["fate_art_material_role"]="EyeInk";o["fate_art_export_node"]="Fate_ActualS1_AnchoredEyeInk_"+side;o["fate_art_staged"]=False;o["fate_eyeink_real_technical_draft_only"]=True
 mat,mr=ink_material(side);m.materials.append(mat);uv=m.uv_layers.new(name="AuthoredEyeInkUV0");uv.active_render=True
 for p in m.polygons:
  p.use_smooth=True
  for k in p.loop_indices:
   i=m.loops[k].vertex_index;u=i//3/7;v=(i%3)/2;uv.data[k].uv=(u,1-v if side=="R"else v)
 need(I.review_band(skin,b)==b,"Actual fixed artist support band changed")
 ss=I.snapshot(o,True);rows=[I.attach(skin,o,b,i,kind,fi,cursor,me,False,ss)for i,(_,cursor,kind,fi,me)in enumerate(data)]
 # Each anchor comes from exact finite approved controls; actual canonical
 # re-derivation is independent of our source construction.
 rec=I.make_record(skin,o,b,rows);return o,rec,mr
fail=[];stats={};strips={};strip_trees={}
for side in ("L","R"):
 B=W["sides"][side]["fixed_closed_rim_band_witness"];controls=P["sides"][side]["explicit_stations"];o,record,mat=strip_source(side,B,controls);strips[side]=o
 rp=out/f"actual-{side}-attachment-witness.json";I.write_new(rp,record)
 try:
  V,p=I.evaluate(skin,o,record)
 except(ValueError,RuntimeError)as exc:
  fail.append({"side":side,"stage":"canonical_dual_neutral_source_review","reason":str(exc)})
  stats[side]={"canonical_review_exception":str(exc),"attachment_witness_sha256":sha(rp),"material_source":mat,"neutral_geometry_pass":False};continue
 rawB,RT,RV=tree(o);mp=I.reconstructed_mesh(o,V)
 try:
  preB,PT,PV=tree(o,mp)
  need(canon([list(v)for v in RV])==p["actual_authored_strip"]["world_vertex_rows_sha256"] and canon([list(v)for v in PV])==p["actual_reconstructed_preview"]["world_vertex_rows_sha256"],"Actual independent raw/preview points not identical to canonical proof")
  for q,m in ((p["actual_authored_strip"],o.data),(p["actual_reconstructed_preview"],mp)):
   need(canon([{"parent":x.polygon_index,"vertices":list(x.vertices),"loops":list(x.loops)}for x in m.loop_triangles])==q["triangle_rows_sha256"],"Independent actual triangle rows differ")
  checks={k:{"actual_artist_raw_BVH_pairs":len(rawB.overlap(B)),"actual_rebuilt_preview_BVH_pairs":len(preB.overlap(B))}for k,B in obstacle_trees.items()}
  strip_trees[side]=(rawB,preB)
 finally:bpy.data.meshes.remove(mp)
 if not p["neutral_geometry_pass"]:fail.append({"side":side,"stage":"canonical_dual_neutral_fixed_skin_contact_or_orientation","actual_canonical_review":p})
 if any(any(q.values())for q in checks.values()):fail.append({"side":side,"stage":"independent_immutable_raw_or_old_eye_contact","actual_external_contacts":checks})
 stats[side]={"attachment_witness_sha256":sha(rp),"actual_canonical_dual_neutral_review":p,"independent_actual_raw_original_and_old_eye_geometry_contacts":checks,"material_source":mat,"actual_authored_strip_source_snapshot":I.snapshot(o,True)}
if set(strip_trees)=={"L","R"}:
 pair={("L_raw"if i==0 else"L_preview")+"__"+("R_raw"if j==0 else"R_preview"):len(a.overlap(b))for i,a in enumerate(strip_trees["L"])for j,b in enumerate(strip_trees["R"])}
 if any(pair.values()):fail.append({"stage":"actual_opposite_strip_layer_contact","contacts":pair})
else:pair={"both_canonical_layers_available":False}
need(I.snapshot(skin)==skin_before and sha(fixed)==EXPECTED_FIXED and sha(raw_original)==EXPECTED_RAW and sha(old_eye)==EXPECTED_OLD_EYE,"Immutable approved source changed")
# Remove exact collision-only append objects; no previous eyes or raw
# source duplicate in authored result. Keep fixed owner and two strips only.
for o in [raw_obj,*eyes]:bpy.data.objects.remove(o,do_unlink=True)
bpy.data.collections.remove(temp)
removed_counts={}
for k,collection in (("mesh",bpy.data.meshes),("material",bpy.data.materials),("image",bpy.data.images)):
 removed_counts[k]=0
 for data in comparison_blocks[k]:
  if data.use_fake_user:data.use_fake_user=False
  need(data.users==0,"Transient collision-only datablock unexpectedly still in use; no source save")
  collection.remove(data);removed_counts[k]+=1
need(set(o.name for o in s.objects if o.type=="MESH")=={skin.name,*[o.name for o in strips.values()]},"Unexpected geometry in technical authoring source")
bpy.context.preferences.filepaths.save_version=0
target=out/("Fate-Primary02-ActualAnchoredEyeInk-REJECTED.blend"if fail else"Fate-Primary02-ActualAnchoredEyeInk-DRAFT.blend")
bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)
doc={"kind":"one_primary02_actual_fixed_S1_explicit_anchored_eyeink_source_diagnostic","exact_fixed_skin_source_sha256":EXPECTED_FIXED,"exact_original_raw_skin_sha256":EXPECTED_RAW,"exact_old_eye_source_sha256":EXPECTED_OLD_EYE,"exact_manual_controls_plan_sha256":EXPECTED_PLAN,"private_actual_station_witness_sha256":EXPECTED_WITNESS,"hardened_EyeInk_module_sha256":MODULE,"candidate_source_sha256":sha(target),"fixed_skin_source_data_unchanged":True,"all_original_source_files_unchanged":True,"no_new_face_or_eyeball":True,"original_raw_body_absolute_pass":False,"immutable_raw_collision_geometry":raw_rec,"immutable_old_eye_collision_geometry":eye_data,"transient_comparison_only_datablocks_removed":removed_counts,"actual_anchored_strip_source_sides":stats,"actual_opposite_strip_raw_preview_contacts":pair,"actual_gate_failures":fail,"actual_neutral_source_contact_pass":not fail,"actual_alpha_or_visual_accepted":False,"original_skin_art_accepted":False,"pose_rig_native_accepted":False}
(out/"receipt.json").write_text(json.dumps(doc,indent=2));print(json.dumps({"candidate_source_sha256":sha(target),"actual_neutral_source_contact_pass":not fail,"actual_gate_failures":fail,"actual_per_side":{k:v.get("independent_actual_raw_original_and_old_eye_geometry_contacts")for k,v in stats.items()}},indent=2))
