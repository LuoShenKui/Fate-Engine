"""Exact CC0 adult connected anatomy derivative study, not production art.
Keep source topology and multires, translate to neutral grounded metre frame.
No user reference, third-party VRoid geometry, original Fate mutation or signing.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector
from collections import Counter
source,upstream,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def digest(x):return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def rows(o):return {"vertices":[list(v.co)for v in o.data.vertices],"faces":[list(p.vertices)for p in o.data.polygons]}
bpy.ops.wm.read_factory_settings(use_empty=True);s=bpy.context.scene
names=["GEO-body_female_realistic","GEO-body_female_realistic.eye.L","GEO-body_female_realistic.eye.R"]
with bpy.data.libraries.load(str(source),link=False)as(src,dst):
 assert all(n in src.objects for n in names);dst.objects=list(names)
body,L,R=dst.objects
for o in (body,L,R):
 s.collection.objects.link(o)
 if o.animation_data:o.animation_data_clear()
bpy.context.view_layer.update();assert L.parent==body and R.parent==body
old_local={o.name:digest(rows(o))for o in (body,L,R)}
original_body_name=body.name;zmin=min(v.co.z for v in body.data.vertices);zmax=max(v.co.z for v in body.data.vertices)
# Actual upstream original body uses a rigid x-offset and local metre frame.
assert (body.matrix_world.to_3x3().col[0]-Vector((1,0,0))).length<1e-5
for o,new in ((body,"Fate_Artist_CC0_Adult_ConnectedBody_Draft"),(L,"Fate_Artist_CC0_Eye_L_Draft"),(R,"Fate_Artist_CC0_Eye_R_Draft")):
 o["source_upstream_object"]=o.name;o["source_license"]="CC0";o["source_upstream_blend_sha256"]=sha(upstream);o["fate_artist_draft_only"]=True
 o.name=new
body.location=(0,0,-zmin);bpy.context.view_layer.update()
assert all(digest(rows(o))==old_local[o["source_upstream_object"]]for o in (body,L,R))
assert len(body.data.vertices)==10582
assert not any(o.animation_data or o.constraints for o in (body,L,R))
# Exact manifold constructed body source; no attached native skeleton,
# skin/UV/cloth/signing claims. Body is relevant original sculpture reference
# (adult, neutral). Actual images are only head-neck-shoulder crops.
m=body.data;edges=Counter(tuple(sorted((a,b)))for q in (tuple(p.vertices)for p in m.polygons)for a,b in zip(q,q[1:]+q[:1]))
assert all(x==2 for x in edges.values())
s.unit_settings.system="METRIC";s.unit_settings.scale_length=1
s["fate_artist_provenance"]="CC0 Blender Studio Human Base Meshes bundle v1.4.1, adult realistic female reference; neutral technical derivative, not Fate-authored likeness or approved game asset"
s["fate_native_accepted"]=False;s["fate_art_accepted"]=False
# Separate editable draft areas, no generated head/hair or placeholder.
for n in ("Fate_Artist_Anime_Head_Sculpt_Derivative","Fate_Artist_Coherent_Hair_Primary","Fate_Artist_Expression_Retopo","Fate_Artist_Native_Binding_Review"):
 c=bpy.data.collections.new(n);s.collection.children.link(c);c["empty_artist_area"]=True
# Deliberately chosen lower-jaw/menton inspection landmark based on exact
# profile transition, not automatically inferred likeness or hidden skull.
# Body local actual front chin vertices in 1.416..1.426m band.
verts=[v.co.copy()for v in body.data.vertices]
crown=max(verts,key=lambda p:p.z)
chin=min((p for p in verts if abs(p.x)<.012 and 1.415<=p.z<=1.426),key=lambda p:p.y)
# Verify actual chest framing keeps view above lower torso.
C=body.matrix_world@crown;M=body.matrix_world@chin;H=C.z-M.z
assert .17<H<.27
def sec(o,z):
    V=[o.matrix_world@v.co for v in o.data.vertices];P=[]
    for e in o.data.edges:
        a,b=(V[i]for i in e.vertices)
        if a.z==b.z:
            if abs(a.z-z)<1e-8:P.extend((a,b))
            continue
        if min(a.z,b.z)<=z<=max(a.z,b.z):P.append(a.lerp(b,(z-a.z)/(b.z-a.z)))
    if not P:return None
    return {"width_over_head_height":(max(v.x for v in P)-min(v.x for v in P))/H,"depth_over_head_height":(max(v.y for v in P)-min(v.y for v in P))/H}
eyes=[]
for o in (L,R):
 v=[o.matrix_world@p.co for p in o.data.vertices];center=Vector([(min(p[i]for p in v)+max(p[i]for p in v))*.5 for i in range(3)])
 eyes.append({"center":center,"width":max(p.x for p in v)-min(p.x for p in v)})
nose=min((body.matrix_world@p for p in verts if abs(p.x)<.008 and 1.475<=p.z<=1.535),key=lambda p:p.y)
# Actual geometry-derived section metrics; manual chin band documented.
metrics={"height_m":zmax-zmin,"head_height_m":H,"crown_to_menton_normalization":"actual crown and explicit selected centerline chin region (manual band, not semantic source landmark)","eye_centers_height_over_head_height":sum(x["center"].z-M.z for x in eyes)/(2*H),"eye_center_spacing_over_head_height":(eyes[0]["center"]-eyes[1]["center"]).length/H,"eye_diameter_over_head_height":[x["width"]/H for x in eyes],"nose_tip_height_over_head_height":(nose.z-M.z)/H,
         "sections":{label:sec(body,M.z+fraction*H)for label,fraction in (("cranium_70pct",.70),("eye_50pct",.50),("jaw_15pct",.15),("neck_minus_8pct",-.08),("shoulder_minus_30pct",-.30))}}
target=(C+M)*.5;target.x=0
for label,angle in (("front",0),("quarter",45),("profile",90),("rear",180)):
 a=math.radians(angle);o=bpy.data.objects.new("Fate_Adult_Anatomy_"+label,bpy.data.cameras.new("Fate_Adult_Anatomy_"+label));s.collection.objects.link(o);o.data.type="ORTHO";o.data.ortho_scale=1.85*H
 o.location=target+Vector((math.sin(a)*1.3,-math.cos(a)*1.3,0));o.rotation_euler=(target-o.location).to_track_quat("-Z","Y").to_euler()
 if label=="front":s.camera=o
for o in bpy.context.selected_objects:o.select_set(False)
body.select_set(True);bpy.context.view_layer.objects.active=body
for screen in bpy.data.screens:
 for area in screen.areas:
  if area.type=="VIEW_3D":
   area.spaces.active.region_3d.view_perspective="CAMERA"
# No image dependencies in selected source; imported data block should contain no user references.
assert not any(im.packed_file for im in bpy.data.images)
file=out/"Fate-adult-connected-CC0-neutral-art-source-DRAFT.blend";bpy.ops.wm.save_as_mainfile(filepath=str(file),compress=True)
receipt={"kind":"fate.adult_anatomy_cc0_technical_derivative.v1","source_upstream_blend_sha256":sha(upstream),"selective_source_sha256":sha(source),"license":"CC0","upstream_objects":names,"source_geometry_local_digest":old_local,"connected_body_vertices":len(m.vertices),"connected_body_faces":len(m.polygons),"body_nonmanifold_edges":sum(x!=2 for x in edges.values()),"body_source_topology_unchanged":True,"source_multi_res_levels":[{"name":x.name,"levels":x.levels,"render_levels":x.render_levels,"total_levels":x.total_levels}for x in body.modifiers if x.type=="MULTIRES"],"actual_metric_transform":"remove upstream display x-offset, ground source feet, unit metre scale; no shape change","metrics":metrics,"draft_source_sha256":sha(file),"retained_user_reference":False,"native_skin_bound":False,"visual_accepted":False,"runtime_accepted":False}
(out/"receipt.json").write_text(json.dumps(receipt,indent=2))
print(metrics)
