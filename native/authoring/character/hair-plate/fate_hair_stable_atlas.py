"""Opt-in stable atlas/group companion to Fate Hair Plates; authoring draft only."""
bl_info={"name":"Fate Stable Hair Atlas","author":"Fate Engine","version":(0,1,0),"blender":(4,3,0),"location":"3D View > Fate Hair","category":"Object"}
import bpy,json,re
from pathlib import Path
from mathutils import Vector
from bpy.props import BoolProperty,PointerProperty,StringProperty,IntVectorProperty,IntProperty
try:
    from . import fate_hair_plate as hp
except ImportError:
    import fate_hair_plate as hp

VERSION=1
PREVIEW="Fate_HairStableAtlas_preview"
ID=re.compile(r"[A-Za-z][A-Za-z0-9_.-]{0,63}\Z")
UV="Fate_HairPlate_UV0"
def require(ok,msg):
    if not ok:raise ValueError(msg)

def allocation(o,size,padding):
    p=o.fate_hair_stable_atlas
    require(p.enabled and o.type=="CURVE" and o.get(hp.SOURCE)==hp.VERSION,"Only opted-in original Hair Plate guides can reserve the atlas")
    require(ID.fullmatch(p.group_id) and ID.fullmatch(p.lock_id),"Explicit stable group and lock IDs required")
    x,y,w,h=tuple(p.rect_px)
    require(min(x,y)>=0 and w>=2*padding+2 and h>=2*padding+2 and x+w<=size and y+h<=size,
            "Atlas pixel rectangle out of bounds or too small for padding")
    material=o.fate_hair_plate.material;role=o.fate_hair_plate.role
    require(material and material.get("FateHairRole")==role,"Explicit per-lock material role mismatch")
    return {"group_id":p.group_id,"lock_id":p.lock_id,"rect_px":[x,y,w,h],"role":role,
            "material":material.name,"source_object":o.name}

def reservations(scene):
    size=scene.fate_hair_stable_atlas_size;padding=scene.fate_hair_stable_atlas_padding
    require(size in (128,256,512,1024,2048,4096) and 2<=padding<=32,"Choose power-of-two atlas and 2–32px padding")
    records=[allocation(o,size,padding) for o in scene.objects if o.fate_hair_stable_atlas.enabled]
    require(1<=len(records)<=128,"Reserve 1–128 explicit guide slots")
    require(len({x["lock_id"] for x in records})==len(records),"Duplicate stable lock ID")
    for i,a in enumerate(records):
        x,y,w,h=a["rect_px"]
        for b in records[i+1:]:
            u,v,q,r=b["rect_px"]
            # Allocations may touch at exclusive borders. Each painted
            # interior is independently inset by the declared padding.
            require(not(x<u+q and u<x+w and y<v+r and v<y+h),
                    "Overlapping atlas allocations: "+a["lock_id"]+" / "+b["lock_id"])
    return {"version":VERSION,"size_px":size,"padding_px":padding,"locks":sorted(records,key=lambda r:r["lock_id"])}

def snapshot(scene,curves):
    policy=reservations(scene)
    by_name={x["source_object"]:x for x in policy["locks"]}
    require(curves and all(x.name in by_name for x in curves),"Every selected guide needs an explicit stable atlas reservation")
    source,plates=hp.snapshot(scene,curves)
    selected=[by_name[p[0]["name"]] for p in plates]
    # Do not bind the digest to unrelated unused reservations. Adding a
    # nonoverlapping lock must not move or invalidate previously painted UVs.
    selected_inputs={"version":VERSION,"atlas_size_px":policy["size_px"],
                     "padding_px":policy["padding_px"],"plate_source":source,"locks":selected}
    return selected_inputs,plates,selected,policy

def assemble(plates,selected,size,padding):
    verts,faces,_,seams,mi,materials=hp.assemble(plates)
    uv=[]; ranges=[];vbase=0;fbase=0
    for p,a in zip(plates,selected):
        x,y,w,h=a["rect_px"]
        left,bottom=(x+padding)/size,(y+padding)/size
        right,top=(x+w-padding)/size,(y+h-padding)/size
        start=len(uv)
        # Existing local U across artist camber/width, V along true arc
        # length. Artist chooses pixel allocation; no selection/name repack.
        uv += [(left+(right-left)*u,bottom+(top-bottom)*v) for u,v in p[3]]
        require(len(uv)-start==len(p[1]),"Plate UV/vertex stream mismatch")
        ranges.append({**a,"vertex_start":vbase,"vertex_count":len(p[1]),
                       "face_start":fbase,"face_count":len(p[2]),"paint_rect_uv":[left,bottom,right,top]})
        vbase+=len(p[1]);fbase+=len(p[2])
    require(len(uv)==len(verts),"Incomplete stable UV map")
    return verts,faces,uv,seams,mi,materials,ranges

def build_preview(scene,curves,collection):
    inputs,plates,selected,policy=snapshot(scene,curves)
    verts,faces,uv,seams,mi,materials,ranges=assemble(plates,selected,policy["size_px"],policy["padding_px"])
    mesh=bpy.data.meshes.new("Fate_HairStableAtlas_Draft");mesh.from_pydata(verts,[],faces);mesh.update()
    for m in materials:mesh.materials.append(m)
    lay=mesh.uv_layers.new(name=UV)
    for p,i in zip(mesh.polygons,mi):
        p.material_index=i
        for j in p.loop_indices:lay.data[j].uv=uv[mesh.loops[j].vertex_index]
    for e in mesh.edges:e.use_seam=tuple(sorted(e.vertices)) in seams
    o=bpy.data.objects.new("Fate_HairStableAtlas_Draft",mesh);collection.objects.link(o)
    # Incompatible with old auto-packed preview review by design.
    o[PREVIEW]=VERSION;o["source_names"]=json.dumps([p[0]["name"] for p in plates])
    o["stable_atlas_source_sha256"]=hp.digest(inputs)
    o["stable_atlas_preview_sha256"]=hp.preview_digest(o)
    o["review_status"]="DRAFT_ONLY"
    return o

def review(scene,o):
    require(o and o.type=="MESH" and o.get(PREVIEW)==VERSION and not o.get(hp.PREVIEW)
            and not o.modifiers and not o.constraints and not o.data.shape_keys and o.animation_data is None,
            "Select untouched stable atlas draft")
    names=json.loads(o["source_names"])
    require(len(names)==len(set(names)) and all(scene.objects.get(n) for n in names),"Source guides absent")
    inputs,plates,selected,policy=snapshot(scene,[scene.objects[n] for n in names])
    require(hp.digest(inputs)==o["stable_atlas_source_sha256"],"Stale selected source or atlas allocation")
    require(hp.preview_digest(o)==o["stable_atlas_preview_sha256"],"Edited preview geometry/UV/material/seam")
    vertices,faces,uv,seams,mi,materials,ranges=assemble(plates,selected,policy["size_px"],policy["padding_px"])
    m=o.data;lay=m.uv_layers.active
    require(len(m.vertices)==len(vertices) and len(m.polygons)==len(faces)
            and all((a.co-b).length<1e-6 for a,b in zip(m.vertices,vertices))
            and all(tuple(p.vertices)==q and p.material_index==idx for p,q,idx in zip(m.polygons,faces,mi))
            and list(m.materials)==materials,"Draft does not reproduce source geometry/material")
    require({tuple(sorted(e.vertices)) for e in m.edges if e.use_seam}==seams,"Draft seam mismatch")
    require(all((lay.data[i].uv-Vector(uv[m.loops[i].vertex_index])).length<1e-6 for i in range(len(m.loops))),"Draft stable UV mismatch")
    for r in ranges:
        x0,y0,x1,y1=r["paint_rect_uv"]
        require(r["face_count"]>0,"Empty lock")
        for p in m.polygons[r["face_start"]:r["face_start"]+r["face_count"]]:
            q=[lay.data[i].uv for i in p.loop_indices]
            require(len(q)==4 and sum(q[i].x*q[(i+1)%4].y-q[(i+1)%4].x*q[i].y for i in range(4))*.5>1e-10,
                    "Degenerate or reversed paint UV")
            # Integer-power-of-two bounds are exact f32 representable; knot
            # interpolation stays inside them, not across another island.
            require(all(x0<=u<=x1 and y0<=v<=y1 for u,v in q),"UV escapes artist allocation")
    return {"version":VERSION,"kind":"artist_stable_hair_atlas_draft",
            "selected_source_sha256":o["stable_atlas_source_sha256"],"preview_sha256":o["stable_atlas_preview_sha256"],
            "atlas_policy":policy,"atlas_policy_sha256":hp.digest(policy),"selected":inputs,"lock_ranges":ranges,
            "plates":[p[6] for p in plates],"uv_material_seam_verified":True,
            "body_contact_reviewed":False,"art_accepted":False,"rig_accepted":False,"runtime_accepted":False}

class FateHairStableAtlasSettings(bpy.types.PropertyGroup):
    enabled: BoolProperty(name="Reserve stable hair atlas",default=False)
    group_id: StringProperty(name="Hair group ID")
    lock_id: StringProperty(name="Stable lock ID")
    rect_px: IntVectorProperty(name="Allocated rectangle: x, y, width, height (px)",size=4,default=(0,0,64,128),min=0,max=4096)
class FATEHAIRATLAS_OT_preview(bpy.types.Operator):
    bl_idname="fate_hair_atlas.build_preview";bl_label="Build stable-atlas draft";bl_options={"REGISTER","UNDO"}
    def execute(self,context):
        try:
            require(context.mode=="OBJECT","Object mode required")
            o=build_preview(context.scene,list(context.selected_objects),context.collection)
            for x in context.selected_objects:x.select_set(False)
            o.select_set(True);context.view_layer.objects.active=o
            self.report({"INFO"},"New stable-atlas draft, source and prior paint allocations unchanged")
            return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAIRATLAS_OT_review(bpy.types.Operator):
    bl_idname="fate_hair_atlas.review";bl_label="Audit stable-atlas draft"
    def execute(self,context):
        try:
            r=review(context.scene,context.object)
            self.report({"INFO"},f'{len(r["lock_ranges"])} stable draft locks; art/runtime unapproved')
            return {"FINISHED"}
        except (ValueError,KeyError) as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAIRATLAS_OT_export(bpy.types.Operator):
    bl_idname="fate_hair_atlas.export_review";bl_label="Export stable-atlas review"
    filepath: StringProperty(subtype="FILE_PATH")
    def invoke(self,context,event):
        context.window_manager.fileselect_add(self);return {"RUNNING_MODAL"}
    def execute(self,context):
        try:
            r=review(context.scene,context.object);p=Path(bpy.path.abspath(self.filepath))
            require(p.suffix==".json" and p.parent.is_dir(),"Choose a new JSON report path")
            with p.open("x",encoding="utf8") as f:json.dump(r,f,indent=2)
            return {"FINISHED"}
        except (ValueError,OSError,KeyError) as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAIRATLAS_PT_panel(bpy.types.Panel):
    bl_label="Stable Hair Atlas (opt-in draft)";bl_idname="FATEHAIRATLAS_PT_panel"
    bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Hair"
    def draw(self,context):
        l=self.layout;l.prop(context.scene,"fate_hair_stable_atlas_size");l.prop(context.scene,"fate_hair_stable_atlas_padding")
        o=context.object
        if o and o.get(hp.SOURCE)==hp.VERSION:
            p=o.fate_hair_stable_atlas;l.prop(p,"enabled")
            for k in ("group_id","lock_id","rect_px"):l.prop(p,k)
            l.label(text="Existing Hair Plate guide owns shape and material.")
        l.operator("fate_hair_atlas.build_preview");l.operator("fate_hair_atlas.review");l.operator("fate_hair_atlas.export_review")
        l.label(text="Independent paint slots only; no bind/sign/art approval.")
CLASSES=(FateHairStableAtlasSettings,FATEHAIRATLAS_OT_preview,FATEHAIRATLAS_OT_review,FATEHAIRATLAS_OT_export,FATEHAIRATLAS_PT_panel)
def register():
    require(hasattr(bpy.types.Object,"fate_hair_plate"),"Register canonical Fate Hair Plates first")
    require(not any(hasattr(bpy.types,x.__name__) for x in CLASSES)
            and not hasattr(bpy.types.Object,"fate_hair_stable_atlas")
            and not hasattr(bpy.types.Scene,"fate_hair_stable_atlas_size")
            and not hasattr(bpy.types.Scene,"fate_hair_stable_atlas_padding"),"Stable atlas module already registered")
    for c in CLASSES:bpy.utils.register_class(c)
    bpy.types.Object.fate_hair_stable_atlas=PointerProperty(type=FateHairStableAtlasSettings)
    bpy.types.Scene.fate_hair_stable_atlas_size=IntProperty(name="Atlas dimension (px)",default=512,min=128,max=4096)
    bpy.types.Scene.fate_hair_stable_atlas_padding=IntProperty(name="Interior padding (px)",default=8,min=2,max=32)
def unregister():
    del bpy.types.Scene.fate_hair_stable_atlas_padding;del bpy.types.Scene.fate_hair_stable_atlas_size
    del bpy.types.Object.fate_hair_stable_atlas
    for c in reversed(CLASSES):bpy.utils.unregister_class(c)
