"""Actual independent adult CC0 skull side-part bob artist guide draft.
Manual 3D guide knots/widths, existing HairPlate and stable UV companion.
No old Fate hair, no helmet/tubes, no reference pixels, no runtime admission.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector,Quaternion
from mathutils.bvhtree import BVHTree
from collections import defaultdict,Counter
source,canonical,companion,out=map(Path,sys.argv[sys.argv.index("--")+1:])
out.mkdir(exist_ok=False);sys.path.insert(0,str(canonical));sys.path.insert(0,str(companion))
import fate_hair_plate as hp
import fate_hair_stable_atlas as atlas
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(ok,msg):
    if not ok:raise ValueError(msg)
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
before=sha(source);need(before=="1188a58ac79323729c700487d869dc0e3a63f142750a77a230f198878906d0ba","wrong adult skull source")
hp.register();atlas.register()
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);scene=bpy.context.scene
body=scene.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"]
eyes=[scene.objects["Fate_Artist_CC0_Eye_"+side+"_Draft"]for side in ("L","R")]
key="FATE_ARTIST_OrbitalAlmond_EnclosedSocket02"
objects=[body]+eyes
def body_digest():
    return digest([{"name":o.name,"matrix":[list(r)for r in o.matrix_world],
                    "faces":[list(p.vertices)for p in o.data.polygons],
                    "keys":{k.name:[list(v.co)for v in k.data]for k in o.data.shape_keys.key_blocks}}
                   for o in objects])
unchanged=body_digest()
for o in objects:o.data.shape_keys.key_blocks[key].value=1.
bpy.context.view_layer.update()
def eval_tri(o):
    dg=bpy.context.evaluated_depsgraph_get();e=o.evaluated_get(dg);m=e.to_mesh()
    m.calc_loop_triangles();v=[e.matrix_world@x.co for x in m.vertices];t=[tuple(x.vertices)for x in m.loop_triangles]
    e.to_mesh_clear();return v,t
V,T=eval_tri(body)
# Exact finite subset of evaluated original head, neck and shoulders for
# scalp/root and hem clearance. No projected ellipsoid, no invented scalp.
keep=[t for t in T if max(V[j].z for j in t)>=1.27]
ids=sorted(set(j for t in keep for j in t));old={j:i for i,j in enumerate(ids)}
sv=[V[j]for j in ids];st=[tuple(old[j]for j in t)for t in keep]
mesh=bpy.data.meshes.new("Actual_Neutral_Upper_Body_Clearance_Witness");mesh.from_pydata(sv,[],st);mesh.update()
scalp=bpy.data.objects.new("Actual_Neutral_Upper_Body_Clearance_Witness",mesh);scene.collection.objects.link(scalp)
scalp.hide_render=True;scalp.hide_set(True);scene.fate_hair_scalp=scalp;scene.fate_hair_root_tolerance=.008
scene.fate_hair_stable_atlas_size=1024;scene.fate_hair_stable_atlas_padding=12
tree=BVHTree.FromPolygons(sv,st,all_triangles=True)
eye_trees=[BVHTree.FromPolygons(*eval_tri(o),all_triangles=True)for o in eyes]
# Manual guide design: -Y front, X asymmetry, Z up in metres. The part lies
# on the +X crown. Broad front locks flow left with staggered y/depth; the
# narrow right front opens the far eye, layered shoulders curve inward.
# Every row is an independently editable actual artist path, not a swept
# tube, generated helmet, or old mesh. Width is full cross-plate width.
# (group, lock id, intended scalp root, manual outer knots, metric widths)
GUIDES=[
 ("SweptFringe","sweep.front",(.020,-.083,1.630),
  [( .002,-.120,1.643),(-.040,-.150,1.607),(-.079,-.153,1.561),(-.096,-.122,1.497),(-.083,-.105,1.439)],
  [.025,.042,.049,.039,.027,.006]),
 ("SweptFringe","sweep.middle",(.025,-.048,1.638),
  [(-.017,-.073,1.660),(-.057,-.124,1.623),(-.092,-.132,1.568),(-.108,-.087,1.497),(-.098,-.075,1.432)],
  [.027,.048,.050,.043,.032,.007]),
 ("SweptFringe","sweep.crown",(.024,-.013,1.634),
  [(-.024,-.025,1.655),(-.076,-.054,1.622),(-.115,-.055,1.566),(-.124,-.035,1.488),(-.107,-.027,1.416)],
  [.029,.050,.056,.044,.033,.010]),
 ("OpenPart","part.front",(.049,-.077,1.616),
  [( .066,-.118,1.619),( .086,-.141,1.579),( .097,-.132,1.532),( .099,-.096,1.469),( .080,-.103,1.424)],
  [.019,.035,.040,.037,.026,.007]),
 ("OpenPart","part.middle",(.053,-.041,1.621),
  [( .078,-.066,1.629),( .101,-.090,1.578),( .115,-.061,1.502),( .107,-.044,1.435)],
  [.024,.043,.050,.047,.009]),
 ("OpenPart","part.side",(.049,-.003,1.617),
  [( .086,-.011,1.632),( .111,-.018,1.577),( .122,.004,1.490),( .106,.004,1.418)],
  [.026,.045,.056,.046,.010]),
 ("BackCrown","back.left.side",(-.049,.006,1.619),
  [(-.083,.046,1.610),(-.103,.061,1.553),(-.111,.067,1.475),(-.088,.041,1.412)],
  [.025,.045,.052,.047,.018]),
 ("BackCrown","back.left.inner",(-.020,.018,1.624),
  [(-.036,.064,1.609),(-.051,.087,1.549),(-.059,.096,1.476),(-.046,.075,1.400)],
  [.022,.047,.051,.047,.020]),
 ("BackCrown","back.center",(.006,.025,1.619),
  [( .002,.083,1.610),( .006,.101,1.550),( .004,.102,1.475),( .004,.079,1.398)],
  [.019,.045,.047,.049,.024]),
 ("BackCrown","back.right.inner",(.029,.020,1.614),
  [( .034,.071,1.611),( .058,.097,1.551),( .062,.090,1.482),( .051,.072,1.406)],
  [.016,.046,.052,.051,.020]),
 ("BackCrown","back.right.side",(.052,.025,1.605),
  [( .087,.034,1.610),( .112,.045,1.551),( .113,.060,1.484),( .084,.035,1.423)],
  [.015,.043,.050,.047,.017]),
]
hair_collection=bpy.data.collections.new("Artist Side-Part Bob — editable source guides");scene.collection.children.link(hair_collection)
preview_collection=bpy.data.collections.new("Artist Side-Part Bob — unapproved draft");scene.collection.children.link(preview_collection)
def outward(p):
    # Artist-defined approximate outward frame for each manually authored
    # path; only guides the cross-section roll, not mesh position or shape.
    return Vector((p.x,p.y+.048,max(0.,p.z-1.55)*.8))
def signed_angle(a,b,axis):return math.atan2(axis.dot(a.cross(b)),max(-1.,min(1.,a.dot(b))))
def make_guide(i,record):
    group,name,root,knots,widths=record
    center,normal,tri,dist=tree.find_nearest(Vector(root))
    need(center is not None and dist<.023 and center.z>1.58,"Artist root target not actual crown/scalp: "+name)
    # Root is the actual scalp closest point; all subsequent knots remain
    # the explicitly authored outer shape. Don't auto-correct geometry.
    P=[center]+[Vector(q)for q in knots]
    data=bpy.data.curves.new("Bob_Guide_"+name,"CURVE");data.dimensions="3D"
    s=data.splines.new("BEZIER");s.bezier_points.add(len(P)-1);points=s.bezier_points
    for j,k in enumerate(points):
        prev=P[max(0,j-1)];nxt=P[min(j+1,len(P)-1)];direction=(nxt-prev).normalized()
        # Smooth artist tangent; adjacent control lengths use actual
        # segment chord, maintaining editability and endpoint taper.
        k.co=P[j];k.handle_left_type="FREE";k.handle_right_type="FREE"
        k.handle_left=P[j]-direction*((P[j]-prev).length/3 if j else (nxt-P[j]).length/3)
        k.handle_right=P[j]+direction*((nxt-P[j]).length/3 if j<len(P)-1 else (P[j]-prev).length/3)
        k.radius=widths[j]/.05;k.tilt=0.
    o=bpy.data.objects.new("Bob_Guide_"+name,data);hair_collection.objects.link(o);o[hp.SOURCE]=hp.VERSION
    p=o.fate_hair_plate;p.width_m=.05;p.camber_ratio=.10;p.subdivisions=8;p.role="HairDetail" if group=="SweptFringe" or name=="part.front" else "HairBase"
    # Material separation per lock; palette is a temporary clay review
    # aid, no authored pigment or production texture claim.
    mat=bpy.data.materials.new("Draft_"+name);mat["FateHairRole"]=p.role
    color=(.12+.012*(i%3),.068+.006*(i%3),.052+.005*(i%3),1.)
    mat.diffuse_color=color;p.material=mat
    # Existing HairPlate uses a parallel transported frame. At each
    # actual knot author roll to maintain a visible outward broad sheet,
    # instead of an uncontrolled twist. Calculate from same sampled
    # Bezier tangents; retain actual editable tilt keys.
    tang=(points[0].handle_right-points[0].co).normalized()
    start=normal.cross(tang)
    if start.length<=.2:start=outward(P[0]).normalized().cross(tang)
    need(start.length>.15,"Invalid explicit root width axis "+name);axis=start.normalized();p.root_axis=axis
    prev_t=tang;prev_angle=0.
    for j,(a,b)in enumerate(zip(points,points[1:])):
        for k in range(1,p.subdivisions+1):
            pos,t=hp.bezier(a,b,k/p.subdivisions);t.normalize()
            axis=prev_t.rotation_difference(t)@axis;axis=(axis-t*axis.dot(t)).normalized();prev_t=t
            if k==p.subdivisions:
                desired=outward(pos).cross(t)
                need(desired.length>.015,"Ambiguous authored cross-section "+name)
                angle=signed_angle(axis,desired.normalized(),t)
                while angle-prev_angle>math.pi:angle-=2*math.pi
                while angle-prev_angle<-math.pi:angle+=2*math.pi
                need(abs(angle)<=math.tau,"Excessive authored guide twist "+name);b.tilt=angle;prev_angle=angle
    alloc=o.fate_hair_stable_atlas;alloc.enabled=True;alloc.group_id=group;alloc.lock_id=name
    # Independent stable atlas reservations; actual artist can retain and
    # paint each lock after shape review. Broad hero locks get tall rects.
    alloc.rect_px=((i%4)*256,(i//4)*336,248,328)
    o.hide_render=True
    return o,{"lock_id":name,"group_id":group,"root_target_gap_m":float(dist),"root_triangle":int(tri),"manual_knots_count":len(P)}
guides=[];roots=[]
for i,r in enumerate(GUIDES):
    o,root=make_guide(i,r);guides.append(o);roots.append(root)
bpy.context.view_layer.update()
# Strict existing per-plate/root/scalp contract plus exact interlock/eye
# measurements. Preview is explicitly rejected if ANY gate fails; still
# create separate diagnostic mesh to inspect the actual art design.
policy=atlas.reservations(scene);by_name={r["source_object"]:r for r in policy["locks"]}
plates=[];selected=[];audit=[];trees=[];triangles=[]
for o in sorted(guides,key=lambda q:q.name):
    d,v,f,uv,seams=hp.make_plate(o);tri=hp.triangle_list(f);bvh=BVHTree.FromPolygons(v,tri,all_triangles=True)
    badquad=sum((v[b]-v[a]).cross(v[c]-v[a]).length<=1e-9 or (v[e]-v[x]).cross(v[z]-v[x]).length<=1e-9 or
                (v[b]-v[a]).cross(v[c]-v[a]).normalized().dot((v[e]-v[x]).cross(v[z]-v[x]).normalized())<=.25
                for (a,b,c),(x,e,z)in zip(tri[::2],tri[1::2]))
    root_gap=max(tree.find_nearest(q)[3]for q in v[:5])
    nonroot=[(i,j)for i,j in bvh.overlap(tree)if i//8>0]
    self_hits=[(i,j)for i,j in bvh.overlap(bvh)if i<j and not set(tri[i])&set(tri[j])]
    eye_hits=sum(len(bvh.overlap(t))for t in eye_trees)
    result={"lock_id":by_name[o.name]["lock_id"],"vertices":len(v),"quads":len(f),"root_max_gap_m":float(root_gap),
            "nonroot_actual_body_triangle_pairs":len(nonroot),"nonadjacent_self_pairs":len(self_hits),
            "bad_quads":badquad,"actual_eye_triangle_pairs":eye_hits}
    audit.append(result);trees.append(bvh);triangles.append(tri)
    selected.append(by_name[o.name]);plates.append((d,v,f,uv,seams,bvh,result))
pairs=[]
for i,a in enumerate(trees):
    for j,b in enumerate(trees[i+1:],i+1):
        hits=a.overlap(b)
        if hits:pairs.append({"a":audit[i]["lock_id"],"b":audit[j]["lock_id"],"triangle_pairs":len(hits)})
strict=(not pairs and all(r["root_max_gap_m"]<=.008 and not r["nonroot_actual_body_triangle_pairs"] and
                          not r["nonadjacent_self_pairs"] and not r["bad_quads"] and not r["actual_eye_triangle_pairs"]for r in audit))
if strict:
    preview=atlas.build_preview(scene,guides,preview_collection);review=atlas.review(scene,preview)
else:
    # The failed candidate is a real editable diagnostic, never marked
    # as accepted stable-atlas output. Reuse exact geometry/UV assembly.
    verts,faces,uv,seams,mi,mats,ranges=atlas.assemble(plates,selected,policy["size_px"],policy["padding_px"])
    mesh=bpy.data.meshes.new("Bob_V02_Rejected_Diagnostic");mesh.from_pydata(verts,[],faces);mesh.update()
    for m in mats:mesh.materials.append(m)
    lay=mesh.uv_layers.new(name=atlas.UV)
    for p,i in zip(mesh.polygons,mi):
        p.material_index=i;p.use_smooth=True
        for j in p.loop_indices:lay.data[j].uv=uv[mesh.loops[j].vertex_index]
    for e in mesh.edges:e.use_seam=tuple(sorted(e.vertices)) in seams
    preview=bpy.data.objects.new("Bob_V02_Rejected_Diagnostic",mesh);preview_collection.objects.link(preview)
    preview["review_status"]="REJECTED_CONTACT_OR_GEOMETRY"
    review={"lock_ranges":ranges,"uv_material_seam_verified":False,"rejected_diagnostic_only":True}
preview.name="Artist_Bob_V02_Draft";preview.color=(.105,.057,.044,1.)
for p in preview.data.polygons:p.use_smooth=True
for o in guides:o.hide_set(True)
need(body_digest()==unchanged and sha(source)==before,"Source body/eyes topology/pigment state changed")
# All three existing body/eye keyed geometries preserved, key weight only
# chosen for the explicit neutral endpoint. No signature or rig route.
path=out/"Fate-Adult-SidePart-Bob02-UNAPPROVED.blend"
bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)
receipt={"source_sha256":before,"body_eye_geometry_sha256":unchanged,"source_body_eye_geometry_unchanged":True,
         "existing_orbital_key":key,"review_weight":1.0,"actual_clearance_proxy_vertices":len(sv),"actual_clearance_proxy_triangles":len(st),
         "guide_source_sha256":digest(GUIDES),"manual_guides":GUIDES,"root_witnesses":roots,"plate_audit":audit,
         "interplate_pairs":pairs,"strict_source_gate_pass":strict,"stable_atlas_policy":policy,"draft_review":review,
         "preview_object":preview.name,"guide_revision":"Explicit Bob02 crown/back layer separation and broad hem; prior exact Bob01 contact rows",
         "blend_sha256":sha(path),"art_accepted":False,"rig_accepted":False,"runtime_accepted":False}
(out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
print(json.dumps({"strict":strict,"plates":audit,"interplate_pairs":pairs,"blend_sha256":receipt["blend_sha256"]},indent=2))
