"""Opt-in artist-authored CLOSED hair lock source (not an automatic hairstyle).
Register alongside existing Fate HairPlate; no default or native admission.
"""
bl_info={"name":"Fate Hair Volume Locks (draft)","author":"Fate Engine","version":(0,1,0),"blender":(4,3,0),"location":"View3D > Fate Hair","category":"Object"}
import bpy, math, json
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from collections import defaultdict
try:
    from . import fate_hair_plate as hp
except ImportError:
    import fate_hair_plate as hp
VERSION=1
SOURCE="Fate_HairVolumeLock_source"
PREVIEW="Fate_HairVolumeLock_preview"
SECTION="FateLockSection."
SEAM="FateLockSeam"
UV="Fate_HairVolumeLock_UV0"
require=hp.require
digest=hp.digest

def group_names(o):
    return {g.index:g.name for g in o.vertex_groups}

def lock_source(o):
    require(o and o.type=="MESH" and o.get(SOURCE)==VERSION,"Select a tagged closed-lock ring guide")
    hp.identity_scale(o)
    require(not o.modifiers and not o.constraints and not o.data.shape_keys and o.animation_data is None and o.data.animation_data is None and o.parent is None,"Guide must be independent static wire mesh")
    m=o.data;require(not m.polygons and 12<=len(m.vertices)<=576,"Source must be wire-only artist sections (3–24 rings, 4–24 vertices per ring)")
    names=group_names(o);sections=sorted(n for n in names.values() if n.startswith(SECTION))
    require(3<=len(sections)<=24 and sections==[f"{SECTION}{i:03d}" for i in range(len(sections))] and set(names.values())==set(sections)|{SEAM},"Explicit contiguous section groups 000=root, seam group, no ambiguous group names")
    groups=defaultdict(list);seams=[];membership={}
    for row in m.vertices:
        gs=[names[x.group] for x in row.groups]
        require(all(abs(x.weight-1)<1e-7 for x in row.groups),"Section/seam membership must be exactly weight 1")
        own=[g for g in gs if g!=SEAM];require(len(own)==1,"Every guide vertex must belong to exactly one section")
        groups[own[0]].append(row.index);membership[row.index]=own[0]
        if SEAM in gs:seams.append(row.index)
    counts={len(groups[n]) for n in sections}
    require(len(counts)==1 and 4<=next(iter(counts))<=24,"All rings need the same explicit 4–24 vertices")
    n=next(iter(counts));neighbors=defaultdict(set);edges=set()
    for e in m.edges:
        a,b=e.vertices;key=tuple(sorted((a,b)))
        require(a!=b and key not in edges and membership[a]==membership[b],"Wire edges must join distinct vertices in the same section only")
        edges.add(key);neighbors[a].add(b);neighbors[b].add(a)
    require(len(edges)==len(m.vertices) and all(len(neighbors[i])==2 for i in membership),"Each closed ring must have exactly two neighbors per vertex")
    v=[o.matrix_world@x.co for x in m.vertices];require(all(hp.finite(x) for x in v),"Nonfinite guide position")
    require(len(m.materials)==1 and m.materials[0] is not None and m.materials[0].get("FateHairRole") in ("HairBase","HairDetail"),"Assign exactly one explicit HairBase/HairDetail material")
    material=m.materials[0]
    # Artist declares the one seam vertex; traverse the actual edge graph,
    # never guess correspondence by old indices or nearest ring geometry.
    rings=[];centers=[]
    for g in sections:
        roots=set(groups[g])&set(seams)
        require(len(roots)==1,"Each ring must own exactly one declared UV seam vertex")
        start=next(iter(roots));cur=start;prev=None;ordered=[]
        for _ in range(n):
            require(cur not in ordered,"Section contains disconnected cycles")
            ordered.append(cur);choices=neighbors[cur]-({prev} if prev is not None else set())
            nxt=min(choices) if prev is None else next(iter(choices));prev,cur=cur,nxt
        require(cur==start and set(ordered)==set(groups[g]),"Section is not one closed cycle")
        points=[v[i] for i in ordered];rings.append(ordered);centers.append(sum(points,Vector())/n)
    seg=[(b-a) for a,b in zip(centers,centers[1:])]
    require(all(.0005<x.length<.2 for x in seg) and sum(x.length for x in seg)<1.2,"Section order has collapsed/overlong interval")
    tan=[x.normalized() for x in seg]
    require(all(a.dot(b)>.25 for a,b in zip(tan,tan[1:])),"Section center path reverses or folds")
    tangents=[tan[0]]+[(a+b).normalized() for a,b in zip(tan,tan[1:])]+[tan[-1]]
    rows=[];normals=[]
    for i,(ids,c,t) in enumerate(zip(rings,centers,tangents)):
        p=[v[j] for j in ids];normal=sum(((a-c).cross(b-c) for a,b in zip(p,p[1:]+p[:1])),Vector())
        require(normal.length>1e-9,"Collapsed or self-cancelling ring area")
        normal.normalize()
        if normal.dot(t)<0:ids=ids[:1]+ids[:0:-1];p=[v[j] for j in ids];normal.negate()
        require(normal.dot(t)>.35,"Section plane is nearly parallel to the lock path")
        radial=[x-c for x in p];radius=max(x.length for x in radial)
        require(.0005<radius<.12 and min(x.length for x in radial)>.0002,"Section radial extent invalid")
        require(max(abs(x.dot(normal)) for x in radial)<=min(.00025,radius*.05),"Section is not a planar cross-section")
        # Every other point strictly inside each CCW edge half-plane.
        # This rejects concavity, crossed/star sections and repeated vertices,
        # and permits reliable fan caps without invented triangulation choices.
        for j,(a,b) in enumerate(zip(p,p[1:]+p[:1])):
            require((a-b).length>.0002,"Collapsed ring edge")
            require(all((b-a).cross(x-a).dot(normal)>1e-10 for k,x in enumerate(p) if k not in (j,(j+1)%n)),"Section is not a simple strictly convex closed ring")
        rows.append(p);normals.append(normal);rings[i]=ids
    # Exact source record includes actual section ordering and declared seam,
    # previous artist topology and material identity only, no texture signing.
    record={"version":VERSION,"name":o.name,"matrix":hp.mat(o),"ring_vertex_indices":rings,"ring_world_positions":[[hp.vec(p) for p in row]for row in rows],"material":material.name,"role":material["FateHairRole"]}
    return record,rows,centers,normals,tangents,material

def nearest_root(scalp,scalp_tri,tree,root,c,t,tol):
    hits=[tree.find_nearest(p) for p in [c]+root]
    require(all(x[0] is not None and x[3]<=tol for x in hits),"Declared root ring is not within the neutral scalp tolerance")
    require(hits[0][1].dot(t)>.15 and all(x[1].dot(hits[0][1])>.65 for x in hits),"Declared root direction is not coherent with the neutral scalp")
    # Competing nearest surfaces within 0.25 mm must be one connected local
    # patch. Broad nearby patch enables adjacency between sparse ring samples.
    competitive=set()
    for p,x in zip([c]+root,hits):
        competitive.update(h[2] for h in tree.find_nearest_range(p,x[3]+.00025))
    radius=max((p-c).length for p in root)
    near=set(h[2] for h in tree.find_nearest_range(c,radius+tol))|competitive
    shares=defaultdict(list)
    for i in near:
        for a,b in zip(scalp_tri[i],scalp_tri[i][1:]+scalp_tri[i][:1]):shares[tuple(sorted((a,b)))].append(i)
    adj=defaultdict(set)
    for owners in shares.values():
        for a in owners:adj[a].update(owners)
    seen={hits[0][2]};todo=list(seen)
    while todo:
        i=todo.pop()
        for j in adj[i]-seen:seen.add(j);todo.append(j)
    require(competitive<=seen and all(x[2] in seen for x in hits),"Ambiguous root: competing disconnected scalp surfaces")
    return max(x[3] for x in hits),sorted(competitive)

def cap_uv(points,c,normal,base):
    x=(points[0]-c).normalized();y=normal.cross(x).normalized()
    r=max((q-c).length for q in points)
    return [(base+.17*(q-c).dot(x)/r,.80+.17*(q-c).dot(y)/r) for q in points]

def geometry(scene,guide):
    rec,rows,centers,normals,tan,material=lock_source(guide)
    require(not any(o!=guide and o.get(SOURCE)==VERSION and o.type=="MESH" and material in list(o.data.materials) for o in scene.objects),"One distinct stable material per independent source lock; shared paint must be explicitly reviewed separately")
    scalp=scene.fate_hair_scalp;sv,st,sh=hp.mesh_snapshot(scalp);tol=scene.fate_hair_root_tolerance
    require(scalp!=guide and .001<=tol<=.008,"Explicit neutral scalp/root tolerance required")
    st=[tuple(t) for t in st];tree=BVHTree.FromPolygons(sv,st,all_triangles=True)
    gap,root_candidates=nearest_root(sv,st,tree,rows[0],centers[0],tan[0],tol)
    n=len(rows[0]);nr=len(rows);v=[p for row in rows for p in row];f=[];uv=[];tri=[];tri_regions=[];seams=set()
    lengths=[0.]
    for a,b in zip(centers,centers[1:]):lengths.append(lengths[-1]+(b-a).length)
    for r in range(nr-1):
        for j in range(n):
            a=r*n+j;b=r*n+(j+1)%n;c=b+n;d=a+n
            f.append((a,b,c,d));tri.extend(((a,b,c),(a,c,d)));tri_regions.extend((r,r))
            nn=(v[b]-v[a]).cross(v[c]-v[a]);qq=(v[c]-v[a]).cross(v[d]-v[a])
            radial=(v[a]+v[b]+v[c]+v[d])*.25-(centers[r]+centers[r+1])*.5
            require(nn.length>1e-9 and qq.length>1e-9 and radial.length>1e-5 and nn.normalized().dot(qq.normalized())>.25 and min(nn.normalized().dot(radial.normalized()),qq.normalized().dot(radial.normalized()))>.1,"Folded or inward-facing loft interval; edit artist ring/declared seam correspondence")
            u0=.03+.94*j/n;u1=.03+.94*(j+1)/n;v0=.03+.53*lengths[r]/lengths[-1];v1=.03+.53*lengths[r+1]/lengths[-1]
            uv.append(((u0,v0),(u1,v0),(u1,v1),(u0,v1)))
        seams.add(tuple(sorted((r*n,(r+1)*n))))
    for root in (True,False):
        r=0 if root else nr-1;offset=r*n;idx=len(v);v.append(centers[r])
        cap_normal=-normals[r] if root else normals[r];base=.25 if root else .75
        u=cap_uv(rows[r],centers[r],cap_normal,base)
        for j in range(n):
            k=(j+1)%n
            a,b=(k,j) if root else (j,k)
            t=(idx,offset+a,offset+b);f.append(t);tri.append(t);tri_regions.append(-1 if root else nr)
            require((v[t[1]]-v[t[0]]).cross(v[t[2]]-v[t[0]]).normalized().dot(cap_normal)>.95,"Inverted cap orientation")
            uv.append(((base,.80),u[a],u[b]));seams.add(tuple(sorted((offset+j,offset+k))))
    # Constructed closed topology must retain opposite winding on every edge.
    incidence=defaultdict(list)
    for poly in tri:
        for a,b in zip(poly,poly[1:]+poly[:1]):incidence[tuple(sorted((a,b)))].append((a,b))
    require(all(len(e)==2 and e[0]==e[1][::-1] for e in incidence.values()) and len(v)-len(incidence)+len(tri)==2,"Loft is not one closed consistently wound genus-zero mesh")
    origin=centers[0];signed_volume=sum((v[a]-origin).dot((v[b]-origin).cross(v[c]-origin))/6 for a,b,c in tri)
    require(signed_volume>1e-9,"Closed lock has nonpositive or negligible signed volume")
    for face in uv:
        area=sum(face[i][0]*face[(i+1)%len(face)][1]-face[(i+1)%len(face)][0]*face[i][1] for i in range(len(face)))*.5
        require(area>1e-9 and all(0<=x<=1 and 0<=y<=1 for x,y in face),"Degenerate or flipped UV island")
    bvh=BVHTree.FromPolygons(v,tri,all_triangles=True)
    self_pairs={(i,j)for i,j in bvh.overlap(bvh) if i<j and not(set(tri[i])&set(tri[j]))}
    require(not self_pairs,"Nonadjacent lock faces self-intersect")
    hits=[(i,j)for i,j in bvh.overlap(tree) if tri_regions[i] not in (-1,0)]
    require(not hits,"Non-root lock intersects neutral scalp")
    rec.update({"neutral_scalp_sha256":sh,"neutral_scalp":scalp.name,"root_tolerance_m":tol})
    return rec,v,f,uv,seams,material,{"root_max_gap_m":gap,"root_competitive_triangles":root_candidates,"rings":nr,"ring_vertices":n,"mesh_vertices":len(v),"triangle_faces":len(tri),"nonadjacent_self_pairs":len(self_pairs),"nonroot_scalp_pairs":len(hits),"boundary_edges":0,"euler":2,"signed_volume_m3":signed_volume,"side_uv_seam_edges":nr-1,"cap_uv_seam_edges":n*2,"material":material.name,"role":material["FateHairRole"]}

def preview_digest(o):
    m=o.data;lay=m.uv_layers.get(UV)
    require(lay and m.uv_layers.active==lay and lay.active_render,"Exact active volume UV0 required")
    return digest({"matrix":hp.mat(o),"positions":[hp.vec(x.co)for x in m.vertices],"faces":[list(p.vertices)for p in m.polygons],"uv":[hp.vec(x.uv)for x in lay.data],"seams":[sorted(e.vertices)for e in m.edges if e.use_seam],"materials":[(x.name,x.get("FateHairRole"))for x in m.materials],"material_indices":[p.material_index for p in m.polygons]})

def build_preview(scene,guide,collection):
    rec,v,f,uv,seams,material,_=geometry(scene,guide)
    mesh=bpy.data.meshes.new("Fate_HairVolumeLock_Preview");mesh.from_pydata(v,[],f);mesh.update()
    mesh.materials.append(material);lay=mesh.uv_layers.new(name=UV);mesh.uv_layers.active=lay;lay.active_render=True
    for poly,chart in zip(mesh.polygons,uv):
        for j,q in zip(poly.loop_indices,chart):lay.data[j].uv=q
    for e in mesh.edges:e.use_seam=tuple(sorted(e.vertices)) in seams
    o=bpy.data.objects.new("Fate_HairVolumeLock_Preview",mesh);collection.objects.link(o)
    o[PREVIEW]=VERSION;o["source_name"]=guide.name;o["source_sha256"]=digest(rec);o["preview_sha256"]=preview_digest(o);o["review_status"]="DRAFT_ONLY"
    return o

def review(scene,o):
    require(o and o.type=="MESH" and o.get(PREVIEW)==VERSION and not o.modifiers and not o.constraints and not o.data.shape_keys and o.animation_data is None and o.parent is None,"Select untouched closed lock preview")
    guide=scene.objects.get(o["source_name"]);rec,v,f,uv,seams,material,stats=geometry(scene,guide)
    require(digest(rec)==o["source_sha256"],"Stale ring or scalp/material source; rebuild")
    require(preview_digest(o)==o["preview_sha256"],"Preview was edited; rebuild")
    m=o.data;lay=m.uv_layers.active
    require(all(abs(o.matrix_world[i][j]-(1. if i==j else 0.))<1e-7 for i in range(4)for j in range(4)),"Generated preview must stay at its exact world transform")
    require(len(m.vertices)==len(v) and len(m.polygons)==len(f) and all((a.co-b).length<1e-7 for a,b in zip(m.vertices,v)) and all(tuple(p.vertices)==q and p.material_index==0 for p,q in zip(m.polygons,f)) and list(m.materials)==[material],"Preview does not reproduce source lock geometry/material")
    require({tuple(sorted(e.vertices))for e in m.edges if e.use_seam}==seams,"Preview seam ownership mismatch")
    require(all((lay.data[j].uv-Vector(q)).length<1e-7 for p,chart in zip(m.polygons,uv)for j,q in zip(p.loop_indices,chart)),"Preview UV corner mismatch")
    return {"version":VERSION,"kind":"artist_closed_volume_lock_draft","source_sha256":o["source_sha256"],"preview_sha256":o["preview_sha256"],"geometry":stats,"uv0_and_seams_verified":True,"closed_manifold_verified":True,"body_contact_reviewed":False,"rig_accepted":False,"art_accepted":False,"runtime_accepted":False}

class FATELOCK_OT_tag(bpy.types.Operator):
    bl_idname="fate_hair_volume.tag_guide";bl_label="Tag artist wire lock";bl_options={"REGISTER","UNDO"}
    def execute(self,context):
        o=context.object
        try:
            require(context.mode=="OBJECT" and o and o.type=="MESH" and not o.get(PREVIEW) and o.get(SOURCE) in (None,VERSION),"Select an artist wire guide")
            prior=o.get(SOURCE);o[SOURCE]=VERSION
            try:lock_source(o)
            except BaseException:
                if prior is None:del o[SOURCE]
                raise
            self.report({"INFO"},"Closed sections tagged; set explicit scalp and build fresh preview.");return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}

class FATELOCK_OT_preview(bpy.types.Operator):
    bl_idname="fate_hair_volume.build_preview";bl_label="Build new closed lock";bl_options={"REGISTER","UNDO"}
    def execute(self,context):
        try:
            require(context.mode=="OBJECT","Object mode required")
            o=build_preview(context.scene,context.object,context.collection)
            for x in context.selected_objects:x.select_set(False)
            o.select_set(True);context.view_layer.objects.active=o
            self.report({"INFO"},"Closed topology and UV draft created, sources unchanged.");return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}

class FATELOCK_OT_review(bpy.types.Operator):
    bl_idname="fate_hair_volume.review";bl_label="Audit closed lock draft"
    def execute(self,context):
        try:
            review(context.scene,context.object);self.report({"INFO"},"Closed geometry/UV verified; art, body contact, rig and runtime unapproved");return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}

class FATELOCK_PT_panel(bpy.types.Panel):
    bl_idname="FATELOCK_PT_panel";bl_label="Fate Closed Volume Locks (opt-in)";bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Hair"
    def draw(self,context):
        l=self.layout;l.label(text="Edit a wire mesh of closed artist rings.");l.label(text="FateLockSection.000 = root; then .001, .002...");l.label(text="FateLockSeam = exactly one vertex per ring.");l.label(text="Assign distinct HairBase/HairDetail material.")
        l.prop(context.scene,"fate_hair_scalp");l.prop(context.scene,"fate_hair_root_tolerance")
        l.operator("fate_hair_volume.tag_guide");l.operator("fate_hair_volume.build_preview");l.operator("fate_hair_volume.review")
        l.label(text="No hairstyle generation, skin, signing or art approval.")

CLASSES=(FATELOCK_OT_tag,FATELOCK_OT_preview,FATELOCK_OT_review,FATELOCK_PT_panel)
def register():
    require(hasattr(bpy.types.Scene,"fate_hair_scalp"),"Register existing Fate Hair Plates first")
    require(not any(hasattr(bpy.types,x.__name__) for x in CLASSES),"Closed lock module already registered")
    for c in CLASSES:bpy.utils.register_class(c)
def unregister():
    for c in reversed(CLASSES):bpy.utils.unregister_class(c)
