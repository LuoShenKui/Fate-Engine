"""Optional explicit selected scalp triangle/root witness. Read-only sources.
No resnap, guide generation, closed loft admission, rig, signing or art approval.
"""
bl_info={"name":"Fate Selected Hair Root Witness (draft)","author":"Fate Engine","version":(0,1,0),"blender":(4,3,0),"location":"View3D > Fate Hair","category":"Object"}
import bpy,math,json,os
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from bpy.props import PointerProperty,StringProperty
try:
    from . import fate_hair_volume_lock as vol
except ImportError:
    import fate_hair_volume_lock as vol
hp=vol.hp;require=hp.require;digest=hp.digest
KIND="fate.artist.selected_hair_root_witness.v1"
CURSOR_PLANE_MAX_M=.00025
BARY_INTERIOR_MIN=1e-5
# Existing canonical nearest_root uses the same 0.25 mm competition band.
# Selecting a triangle does not widen it or exempt a subsequent scalp contact.
ROOT_COMPETITION_M=.00025
MAX_WITNESS_BYTES=65536
BLENDER_CURSOR_FLOAT_MAX=3.4e38

def finite_number(value):
    if type(value) not in (int,float):return False
    try:return math.isfinite(value)
    except (OverflowError,ValueError,TypeError):return False

def finite_cursor(values):
    return isinstance(values,(list,tuple,Vector)) and len(values)==3 and all(finite_number(x) and abs(x)<=BLENDER_CURSOR_FLOAT_MAX for x in values)

def encode_witness(record):
    """Exact common UTF-8/pretty JSON format and byte limit for persistence."""
    try:raw=(json.dumps(record,sort_keys=True,indent=2,allow_nan=False)+"\n").encode("utf-8")
    except (ValueError,TypeError,OverflowError,RecursionError) as exc:
        raise ValueError("Malformed/nonfinite selected root witness JSON") from exc
    require(len(raw)<=MAX_WITNESS_BYTES,"Selected root witness exceeds 65536 serialized bytes; no output written")
    return raw

def write_witness(path,record):
    # Every byte is known and really reviewable before exclusive creation.
    # I/O failure cleanup removes only the file created by this operation.
    raw=encode_witness(record);p=Path(path)
    require(p.suffix==".json" and p.parent.is_dir(),"Choose new JSON path in existing folder")
    created=None
    try:
        with p.open("xb") as f:
            created=os.fstat(f.fileno())
            if f.write(raw)!=len(raw):raise OSError("Incomplete selected root witness write")
            f.flush();os.fsync(f.fileno())
    except OSError:
        if created is not None:
            try:
                current=p.stat(follow_symlinks=False)
                if (current.st_dev,current.st_ino)==(created.st_dev,created.st_ino):p.unlink()
            except OSError:pass
        raise

def _parse_int(token):
    # Valid witness indices are small. Refuse unrepresentable numeric tokens
    # before math.isfinite can overflow on arbitrary Python integers.
    require(len(token.lstrip("-"))<=308,"Nonfinite or oversized numeric token in selected root witness")
    v=int(token);require(finite_number(v),"Nonfinite or oversized numeric token in selected root witness");return v

def _parse_float(token):
    v=float(token);require(finite_number(v),"Nonfinite numeric token in selected root witness");return v

def _parse_constant(token):
    raise ValueError("Nonfinite numeric token in selected root witness")

def read_witness(path):
    p=Path(path)
    require(p.suffix==".json" and p.is_file(),"Choose bounded explicit local root witness JSON")
    with p.open("rb") as f:raw=f.read(MAX_WITNESS_BYTES+1)
    require(0<len(raw)<=MAX_WITNESS_BYTES,"Selected root witness exceeds 65536 serialized bytes or is empty")
    try:return json.loads(raw.decode("utf-8"),parse_int=_parse_int,parse_float=_parse_float,parse_constant=_parse_constant)
    except (UnicodeError,OverflowError,RecursionError) as exc:raise ValueError("Malformed/nonfinite selected root witness JSON") from exc

def scalp_snapshot(scalp):
    require(scalp and scalp.mode=="OBJECT" and not scalp.library and not scalp.data.library,"Select local static neutral scalp in Object Mode")
    v,t,h=hp.mesh_snapshot(scalp)
    m=scalp.data
    topology={"vertex_count":len(m.vertices),"edges":[list(e.vertices)for e in m.edges],"polygons":[list(p.vertices)for p in m.polygons],"actual_loop_triangles":[{"polygon":int(q.polygon_index),"vertices":list(q.vertices)}for q in m.loop_triangles]}
    return v,t,h,digest(topology)

def actual_selected_face(scalp):
    require(scalp and scalp.type=="MESH" and scalp.mode=="OBJECT","Select actual scalp triangle then leave Edit Mode to capture")
    selected=[p.index for p in scalp.data.polygons if p.select and not p.hide]
    require(len(selected)==1,"Select exactly one visible scalp face explicitly")
    require(len(scalp.data.polygons[selected[0]].vertices)==3,"Selected scalp face must already be a triangle (no inferred n-gon diagonal)")
    return selected[0]

def triangle(scalp,face_index,v):
    m=scalp.data
    require(type(face_index)==int and 0<=face_index<len(m.polygons),"Selected scalp face index invalid")
    face=m.polygons[face_index]
    require(len(face.vertices)==3 and len(set(face.vertices))==3,"Selected scalp face must already be a triangle")
    ts=[(i,tuple(q.vertices))for i,q in enumerate(m.loop_triangles) if q.polygon_index==face_index]
    require(len(ts)==1 and set(ts[0][1])==set(face.vertices),"Selected actual triangle ownership is ambiguous")
    tid,ids=ts[0];a,b,c=[v[i]for i in ids];n=(b-a).cross(c-a)
    require(n.length>1e-10,"Degenerate selected scalp triangle")
    return tid,ids,a,b,c,n.normalized()

def barycentric(cursor,a,b,c,normal):
    # The artist chooses the 3D cursor; project only to quantify the
    # selected triangle witness. Never move a source object or cursor.
    signed=(cursor-a).dot(normal)
    require(abs(signed)<=CURSOR_PLANE_MAX_M,"3D cursor is not on the explicitly selected scalp triangle plane")
    p=cursor-normal*signed;e=b-a;f=c-a;g=p-a
    d00=e.dot(e);d01=e.dot(f);d11=f.dot(f);d20=g.dot(e);d21=g.dot(f);den=d00*d11-d01*d01
    require(den>1e-20,"Selected scalp triangle barycentric frame is degenerate")
    y=(d11*d20-d01*d21)/den;z=(d00*d21-d01*d20)/den;x=1.-y-z
    w=(x,y,z)
    require(all(math.isfinite(q) and q>BARY_INTERIOR_MIN and q<1.-BARY_INTERIOR_MIN for q in w),"3D cursor must be strictly inside the explicitly selected scalp triangle, not on edge/outside")
    anchor=a*x+b*y+c*z
    require((anchor-p).length<=1e-7,"Selected barycentric/world reconstruction mismatch")
    return w,anchor,float(signed)

def capture(scene,guide,face_index,cursor_world):
    scalp=scene.fate_hair_scalp
    require(scalp and guide and scalp!=guide and scalp.type=="MESH","Choose distinct explicit scalp and tagged root guide")
    require(scalp.name in scene.objects and scene.objects[scalp.name]==scalp and guide.name in scene.objects and scene.objects[guide.name]==guide,"Both sources must belong to current artist scene")
    require(guide.mode=="OBJECT" and not guide.library and not guide.data.library,"Root guide must be local Object Mode source")
    require(finite_cursor(cursor_world),"Explicit finite representable 3D cursor point required")
    v,t,scalp_hash,topology_hash=scalp_snapshot(scalp)
    guide_rec,rows,centers,normals,tan,_=vol.lock_source(guide);guide_hash=digest(guide_rec)
    tol=float(scene.fate_hair_root_tolerance);require(.001<=tol<=.008,"Root tolerance must remain canonical 1–8 mm")
    tid,ids,a,b,c,normal=triangle(scalp,face_index,v)
    cursor=Vector(cursor_world);weights,anchor,signed=barycentric(cursor,a,b,c,normal)
    center=centers[0];root=rows[0];tree=BVHTree.FromPolygons(v,t,all_triangles=True)
    # Reuse *all* canonical source root guards. Capture is not loft review:
    # root/first interval contact policy and non-root rejection remain in
    # the existing geometry function, completely unmodified.
    gap,competitive=vol.nearest_root(v,t,tree,root,center,tan[0],tol)
    near=tree.find_nearest(center)
    require(near[0] is not None,"Actual root-center nearest scalp unavailable")
    center_competitive=sorted({q[2]for q in tree.find_nearest_range(center,near[3]+ROOT_COMPETITION_M)})
    require(tid in center_competitive,"Selected scalp triangle is not an actual root-center nearest competitor; no automatic reassignment")
    distance=(center-anchor).length
    require(distance<=tol,"Explicit barycentric anchor lies outside the existing root-center tolerance")
    require(normal.dot(tan[0])>.15,"Selected scalp triangle outward normal conflicts with declared root direction")
    return {"kind":KIND,"version":1,"scalp":{"name":scalp.name,"world_geometry_sha256":scalp_hash,"raw_topology_sha256":topology_hash,"matrix":hp.mat(scalp)},
            "guide":{"name":guide.name,"exact_source_sha256":guide_hash,"root_ring_vertex_ids":guide_rec["ring_vertex_indices"][0],"root_world_rows_sha256":digest(guide_rec["ring_world_positions"][0]),"root_center_world_m":hp.vec(center),"root_tangent_world":hp.vec(tan[0])},
            "selected_triangle":{"polygon_index":face_index,"actual_loop_triangle_index":int(tid),"ordered_corner_vertex_ids":list(ids),"corner_world_rows_sha256":digest([hp.vec(x)for x in (a,b,c)]),"outward_normal_world":hp.vec(normal)},
            "explicit_cursor_world_m":hp.vec(cursor),"barycentric_weights":[float(x)for x in weights],"reconstructed_anchor_world_m":hp.vec(anchor),"cursor_plane_signed_gap_m":signed,"root_center_anchor_distance_m":float(distance),"root_tolerance_m":tol,
            "canonical_root_max_gap_m":float(gap),"canonical_competitive_triangle_ids":competitive,"actual_center_competitive_triangle_ids":center_competitive,
            "selected_root_witness_pass":True,"nonroot_scalp_contact_reviewed":False,"closed_loft_reviewed":False,"art_accepted":False,"rig_accepted":False,"native_signed":False}

def review(scene,guide,record):
    encode_witness(record) # reject even compact/in-memory records that cannot be safely captured
    require(isinstance(record,dict) and record.get("kind")==KIND and type(record.get("version"))==int and record["version"]==1,"Unsupported selected root witness")
    try:
        face=record["selected_triangle"]["polygon_index"];cursor=record["explicit_cursor_world_m"];old_scalp=record["scalp"];old_guide=record["guide"]
        require(isinstance(old_scalp,dict) and isinstance(old_guide,dict) and isinstance(cursor,list) and finite_cursor(cursor) and type(face)==int,"Malformed selected root witness")
        scalp=scene.fate_hair_scalp
        require(scalp and guide and scalp.name==old_scalp["name"] and guide.name==old_guide["name"],"Stale or mismatched explicit root source names")
        _,_,world_hash,topo_hash=scalp_snapshot(scalp)
        guide_hash=digest(vol.lock_source(guide)[0])
        require(world_hash==old_scalp["world_geometry_sha256"] and topo_hash==old_scalp["raw_topology_sha256"],"Stale selected scalp geometry/transform/topology")
        require(guide_hash==old_guide["exact_source_sha256"],"Stale selected root guide")
        require(float(scene.fate_hair_root_tolerance)==record["root_tolerance_m"],"Stale selected root tolerance")
    except (KeyError,TypeError,OverflowError) as exc:raise ValueError("Malformed selected root witness") from exc
    derived=capture(scene,guide,face,cursor)
    # No current cursor or nearest-triangle reassignment: validate the exact
    # recorded explicit choice, with every witness field independently rederived.
    require(digest(derived)==digest(record),"Selected root witness fields or barycentric/world anchor are stale/tampered")
    return derived

def selected_capture(context):
    scene=context.scene;scalp=scene.fate_hair_scalp;guide=scene.fate_hair_root_guide
    require(context.mode=="OBJECT" and context.active_object==scalp,"Activate the explicitly selected scalp in Object Mode")
    return capture(scene,guide,actual_selected_face(scalp),scene.cursor.location)

class FATEROOT_OT_capture(bpy.types.Operator):
    bl_idname="fate_hair_root.capture";bl_label="Capture selected scalp root witness"
    filepath:StringProperty(subtype="FILE_PATH")
    def invoke(self,context,event):context.window_manager.fileselect_add(self);return {"RUNNING_MODAL"}
    def execute(self,context):
        try:
            rec=selected_capture(context);p=Path(bpy.path.abspath(self.filepath))
            write_witness(p,rec)
            self.report({"INFO"},"Selected root captured. Non-root contacts and full loft NOT reviewed.");return {"FINISHED"}
        except (ValueError,OSError) as exc:self.report({"ERROR"},str(exc));return {"CANCELLED"}

class FATEROOT_OT_review(bpy.types.Operator):
    bl_idname="fate_hair_root.review";bl_label="Review explicit root witness"
    filepath:StringProperty(subtype="FILE_PATH")
    def invoke(self,context,event):context.window_manager.fileselect_add(self);return {"RUNNING_MODAL"}
    def execute(self,context):
        try:
            p=Path(bpy.path.abspath(self.filepath))
            rec=read_witness(p);r=review(context.scene,context.scene.fate_hair_root_guide,rec)
            self.report({"INFO"},f"Exact root witness {r['root_center_anchor_distance_m']*1000:.2f}mm; full loft/non-root NOT reviewed");return {"FINISHED"}
        except (ValueError,OSError) as exc:self.report({"ERROR"},str(exc));return {"CANCELLED"}

class FATEROOT_PT_panel(bpy.types.Panel):
    bl_idname="FATEROOT_PT_panel";bl_label="Fate Selected Hair Root (opt-in)";bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Hair"
    def draw(self,context):
        l=self.layout;l.label(text="Exact selected scalp triangle, no resnap")
        l.prop(context.scene,"fate_hair_scalp");l.prop(context.scene,"fate_hair_root_guide");l.prop(context.scene,"fate_hair_root_tolerance")
        l.label(text="Select one triangle; exit Edit Mode.")
        l.label(text="Place cursor strictly inside triangle.")
        l.operator("fate_hair_root.capture");l.operator("fate_hair_root.review")
        l.label(text="Root only; closed loft/non-root checks separate.")

CLASSES=(FATEROOT_OT_capture,FATEROOT_OT_review,FATEROOT_PT_panel)
def register():
    require(hasattr(bpy.types.Scene,"fate_hair_scalp") and getattr(vol.FATELOCK_PT_panel,"is_registered",False),"Register existing canonical HairPlate and Closed Volume Locks first")
    require(not hasattr(bpy.types.Scene,"fate_hair_root_guide") and not any(c.is_registered for c in CLASSES),"Selected root witness already registered")
    for c in CLASSES:bpy.utils.register_class(c)
    bpy.types.Scene.fate_hair_root_guide=PointerProperty(name="Explicit artist wire-root source",type=bpy.types.Object,poll=lambda s,o:o.type=="MESH")
def unregister():
    del bpy.types.Scene.fate_hair_root_guide
    for c in reversed(CLASSES):bpy.utils.unregister_class(c)
