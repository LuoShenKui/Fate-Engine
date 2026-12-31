"""Artist primary connected side-part outer volume draft on exact adult graph02.
Manual shared guide network, not a visible cap or independent floating strips.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from collections import Counter
source,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
sys.path.insert(0,str(Path(__file__).parent));import primary_flow_loft_v04 as flow
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)
before=sha(source);need(before=="1188a58ac79323729c700487d869dc0e3a63f142750a77a230f198878906d0ba","wrong source")
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);scene=bpy.context.scene
body=scene.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"];eyes=[scene.objects["Fate_Artist_CC0_Eye_"+s+"_Draft"]for s in ("L","R")];objects=[body]+eyes
key="FATE_ARTIST_OrbitalAlmond_EnclosedSocket02"
def body_digest():
    return flow.digest([{"name":o.name,"matrix":[list(r)for r in o.matrix_world],"faces":[list(p.vertices)for p in o.data.polygons],
                         "keys":{k.name:[list(v.co)for v in k.data]for k in o.data.shape_keys.key_blocks}}for o in objects])
original=body_digest()
for o in objects:o.data.shape_keys.key_blocks[key].value=1.
bpy.context.view_layer.update()
def eval_tri(o):
    dg=bpy.context.evaluated_depsgraph_get();e=o.evaluated_get(dg);m=e.to_mesh();m.calc_loop_triangles()
    v=[e.matrix_world@x.co for x in m.vertices];t=[tuple(x.vertices)for x in m.loop_triangles];e.to_mesh_clear();return v,t
BV,BT=eval_tri(body)
BT=[t for t in BT if max(BV[j].z for j in t)>=1.27]
tree=BVHTree.FromPolygons(BV,BT,all_triangles=True);eye_trees=[BVHTree.FromPolygons(*eval_tri(o),all_triangles=True)for o in eyes]
# Deliberate asymmetrical part path; each root is resolved to the actual
# evaluated scalp and offset a few millimetres outward to preserve part
# clearance. Root points and every following guide remain editable.
PART=[(.035,-.119,1.612),(.036,-.099,1.626),(.034,-.071,1.635),(.022,-.041,1.640),
      (.015,-.009,1.634),(.008,.017,1.624),(0,.033,1.607)]
PART_OFFSETS=[.003,.005,.007,.008,.010,.013,.015]
roots=[];root_records=[]
for target,offset in zip(PART,PART_OFFSETS):
    p,n,i,d=tree.find_nearest(Vector(target));need(p is not None and d<.024 and p.z>1.585,"Part guide not near actual crown")
    roots.append(p+n*offset)
    root_records.append({"target":target,"surface_gap_m":float(d),"source_triangle":int(i),"outward_offset_m":offset})
# One actual shared Bézier boundary at rear is used by BOTH connected
# patches. Every other coordinate is a manual artist boundary path,
# selected in metres for an asymmetrical mature bob, not an ellipsoid.
LEFT=[
 [(-.008,-.140,1.606),(-.035,-.154,1.561),(-.066,-.153,1.534),(-.088,-.116,1.481),(-.076,-.092,1.403)],
 [(-.018,-.129,1.635),(-.056,-.151,1.596),(-.087,-.138,1.547),(-.103,-.087,1.480),(-.085,-.074,1.400)],
 [(-.022,-.099,1.645),(-.072,-.121,1.617),(-.104,-.102,1.550),(-.113,-.050,1.477),(-.091,-.033,1.395)],
 [(-.030,-.058,1.648),(-.083,-.078,1.621),(-.106,-.058,1.550),(-.113,-.013,1.474),(-.087,-.004,1.392)],
 [(-.030,-.016,1.646),(-.075,.005,1.620),(-.097,.010,1.550),(-.100,.036,1.475),(-.077,.045,1.391)],
 [(-.025,.038,1.628),(-.055,.061,1.603),(-.071,.076,1.548),(-.070,.080,1.475),(-.054,.065,1.388)]]
RIGHT=[
 [(.054,-.129,1.614),(.073,-.142,1.584),(.092,-.131,1.550),(.103,-.088,1.487),(.078,-.080,1.409)],
 [(.055,-.104,1.635),(.085,-.120,1.602),(.102,-.100,1.550),(.111,-.055,1.481),(.085,-.052,1.403)],
 [(.059,-.069,1.642),(.092,-.079,1.616),(.113,-.060,1.550),(.115,-.019,1.479),(.091,-.017,1.397)],
 [(.061,-.026,1.644),(.094,-.036,1.618),(.112,-.016,1.550),(.110,.018,1.477),(.081,.017,1.394)],
 [(.054,.015,1.638),(.084,.029,1.610),(.101,.041,1.550),(.099,.056,1.476),(.074,.052,1.391)],
 [(.033,.044,1.623),(.057,.064,1.600),(.074,.077,1.550),(.070,.083,1.477),(.050,.066,1.389)]]
REAR=[(0,.064,1.609),(0,.077,1.566),(0,.080,1.522),(0,.082,1.470),(0,.067,1.387)]
# Broad differentiated primary flow ridges and explicitly staggered,
# curved lower lobe dip/turn; not a second floating strip or shader.
CAMS={"left":[.0050,.0044,.0030,.0040,.0031,.0025],"right":[.0035,.0045,.0031,.0039,.0028,.0022]}
HEM={"left":[(.006,.003),(.009,.004),(.004,.003),(.008,.004),(.005,.003),(.004,.002)],
     "right":[(.007,.004),(.004,.003),(.009,.004),(.005,.003),(.007,.003),(.004,.002)]}
coll=bpy.data.collections.new("Artist Primary Bob Editable Boundaries");scene.collection.children.link(coll)
def source_curve(name,points):
    data=bpy.data.curves.new(name,"CURVE");data.dimensions="3D";s=data.splines.new("BEZIER");s.bezier_points.add(len(points)-1)
    for j,k in enumerate(s.bezier_points):
        p=points[j];u=points[max(0,j-1)];v=points[min(j+1,len(points)-1)]
        t=(v-u).normalized();k.co=p;k.handle_left_type="FREE";k.handle_right_type="FREE"
        k.handle_left=p-t*((p-u).length/3 if j else (v-p).length/3)
        k.handle_right=p+t*((v-p).length/3 if j<len(points)-1 else (p-u).length/3)
    o=bpy.data.objects.new(name,data);coll.objects.link(o);o["FatePrimaryFlowBoundary"]=name;o.hide_render=True;return o
left=[source_curve("Primary.Left.%02d"%i,[roots[i]]+[Vector(x)for x in row])for i,row in enumerate(LEFT)]
right=[source_curve("Primary.Right.%02d"%i,[roots[i]]+[Vector(x)for x in row])for i,row in enumerate(RIGHT)]
rear=source_curve("Primary.SharedRear",[roots[-1]]+[Vector(x)for x in REAR]);left.append(rear);right.append(rear)
bpy.context.view_layer.update()
lofted=flow.loft(left,right,CAMS,HEM)
V,F,owners,uv,panel,seams,part,grid=lofted;raw=flow.audit_topology(V,F)
# Source topology is a single connected shared-boundary outer surface;
# no hair cap filler, no disconnected individual plates.
need(len(raw["components"])==1 and raw["nonmanifold_edge_count"]==0 and raw["inconsistent_winding_edges"]==0 and
     len(raw["boundary_loops"])==1 and raw["boundary_loops"][0]["closed"],"Primary shared topology is incoherent")
hair=flow.mesh_object("Artist_Primary_Bob04_Draft",scene.collection,lofted)
# Exact stable material/UV owner validation at every real Blender corner.
lay=hair.data.uv_layers.active;bad_uv=0
for p,slot in zip(hair.data.polygons,owners):
    rect=panel[slot]["rect_px"];pad=panel[slot]["padding_px"];x,y,w,h=rect
    q=[lay.data[i].uv for i in p.loop_indices]
    bad_uv+=not all((x+pad)/1024<=a<=(x+w-pad)/1024 and (y+pad)/1024<=b<=(y+h-pad)/1024 for a,b in q)
    bad_uv+=sum(q[i].x*q[(i+1)%4].y-q[(i+1)%4].x*q[i].y for i in range(4))*.5<=1e-10
need(bad_uv==0,"Invalid primary UV winding or allocation")
sub=hair.modifiers.new("Primary Surface Smooth Draft","SUBSURF");sub.levels=1;sub.render_levels=1
bpy.context.view_layer.update()
EV,ET=eval_tri(hair)
ra=flow.contact_audit(V,flow.triangles(V,F),tree,eye_trees);ea=flow.contact_audit(EV,ET,tree,eye_trees)
# Actual scalp coverage from source triangle centers along source normals.
# Crown/back/side masks are explicit exploratory anatomical spatial bands,
# not artist quality gates and not proxy ellipsoid rays.
coverage={}
for name,predicate in (
    ("upper_crown",lambda p:p.z>=1.615),
    ("back_crown",lambda p:p.z>=1.575 and p.y>=-.04),
    ("upper_side",lambda p:p.z>=1.565 and abs(p.x)>=.05 and p.y>=-.065)):
    tested=hit=0;maxdist=0.
    for a,b,c in BT:
        p=(BV[a]+BV[b]+BV[c])/3
        if not predicate(p):continue
        normal=(BV[b]-BV[a]).cross(BV[c]-BV[a])
        if normal.length<1e-12:continue
        normal.normalize()
        if normal.dot(Vector((p.x,p.y+.05,max(0.,p.z-1.54))))<0:continue
        tested+=1;loc,n,tri,d=ea["tree"].ray_cast(p+normal*.0001,normal,.065)
        if loc is not None:hit+=1;maxdist=max(maxdist,d)
    coverage[name]={"tested_source_triangles":tested,"covered":hit,"coverage":hit/tested if tested else None,"max_hit_distance_m":maxdist}
for r in (ra,ea):r.pop("tree")
strict=(raw["bad_quads"]==0 and all(not r[k]for r in (ra,ea)for k in ("body_triangle_pairs","eye_triangle_pairs","nonadjacent_self_pairs")))
hair["topology_status"]="DRAFT_STRUCTURAL_PASS" if strict else "REJECTED_CONTACT_OR_GEOMETRY"
for o in left+right:o.hide_set(True)
need(body_digest()==original and sha(source)==before,"Original keyed body/eye geometry changed")
path=out/"Fate-Adult-Primary-Bob04-UNAPPROVED.blend";bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)
receipt={"source_sha256":before,"source_body_eye_geometry_unchanged":True,"body_eye_geometry_sha256":original,
         "existing_orbital_key":key,"review_weight":1.0,"preview_object":hair.name,
         "manual_part_targets":PART,"part_outward_offsets_m":PART_OFFSETS,"manual_left_guides":LEFT,"manual_right_guides":RIGHT,"manual_rear_guide":REAR,"primary_panel_cam_m":CAMS,"primary_panel_hem_dip_inturn_m":HEM,
         "actual_part_root_witness":root_records,"actual_guide_controls_sha256":flow.digest([flow.curve_receipt(o)for o in left+right[:-1]]),
         "grid":grid,"raw_topology":raw,"raw_actual_contacts":ra,"evaluated_actual_contacts":ea,"evaluated_vertices":len(EV),
         "actual_scalp_ray_coverage":coverage,"strict_source_gate_pass":strict,
         "stable_panel_allocations":panel,"uv_invalid_corners_or_faces":bad_uv,"blend_sha256":sha(path),
         "art_accepted":False,"rig_accepted":False,"runtime_accepted":False}
(out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
print(json.dumps({"strict":strict,"raw_topology":raw,"raw_contacts":ra,"evaluated_contacts":ea,"coverage":coverage,"blend_sha256":receipt["blend_sha256"]},indent=2))
