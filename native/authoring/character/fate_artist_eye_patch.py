"""Opt-in source review for real artist-authored curved eye layers.
No eye geometry generation, sphere fallback, face/lid edits, rig or native admission.
"""
bl_info={"name":"Fate Artist Eye Patches (draft)","author":"Fate Engine","version":(0,1,0),"blender":(4,3,0),"location":"View3D > Fate Retopo","category":"Object"}
import bpy,bmesh,math,hashlib,json
from collections import defaultdict
from pathlib import Path
import numpy as np
from bpy.props import PointerProperty,FloatProperty,IntProperty,EnumProperty,StringProperty
try:
    from .fate_face_retopology_workbench import ordered_cycle,edge,canonical,need,component
except ImportError:
    from fate_face_retopology_workbench import ordered_cycle,edge,canonical,need,component
ROW="FATE_EYE_PATCH_ROW_"
LAYER="FateEyePatchLayer"
ALPHA="FateEyePatchAlpha"
ROLE="EyeSurface"
METRE_AREA_EPS=1e-12
UV_AREA_EPS=1e-10

def cross(a,b,c):return (b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0])
def signed_area(p):return sum(p[i][0]*p[(i+1)%len(p)][1]-p[(i+1)%len(p)][0]*p[i][1] for i in range(len(p)))*.5
def bbox(p):return (min(x[0]for x in p),min(x[1]for x in p),max(x[0]for x in p),max(x[1]for x in p))
def intersect(a,b):
    # Sutherland-Hodgman, CCW convex clip triangle. Vertices of this
    # intersection also bound any affine interpolated depth difference.
    p=list(a)
    for i,x in enumerate(b):
        y=b[(i+1)%len(b)];old=p;p=[]
        if not old:return []
        for s,t in zip(old,old[1:]+old[:1]):
            ds,dt=cross(x,y,s),cross(x,y,t);si,ti=ds>=0.,dt>=0.
            if si!=ti:
                q=ds/(ds-dt);p.append((s[0]+q*(t[0]-s[0]),s[1]+q*(t[1]-s[1])))
            if ti:p.append(t)
    return p
def box_overlaps(a,b):return min(a[2],b[2])>max(a[0],b[0]) and min(a[3],b[3])>max(a[1],b[1])
def area(p):return abs(signed_area(p)) if len(p)>2 else 0.
def nonoverlap(tris,eps,kind):
    boxes=[bbox(t)for t in tris]
    for i,a in enumerate(tris):
        for j in range(i):
            if box_overlaps(boxes[i],boxes[j]):
                need(area(intersect(a,tris[j]))<=eps,kind+" triangles overlap in their interiors")
def lifted_z(tri,p):
    a,b,c=tri;den=cross(a,b,c);need(den>0,"Depth plane must use outward projected triangle")
    u=cross(a,p,c)/den;v=cross(a,b,p)/den;return a[2]+u*(b[2]-a[2])+v*(c[2]-a[2])

def frame_matrix(frame):
    need(frame and frame.type=="EMPTY" and frame.parent is None and not frame.constraints and frame.animation_data is None,"Choose explicit static artist eye-frame Empty (+Z outward)")
    m=frame.matrix_world;r=m.to_3x3();axes=[r.col[i] for i in range(3)]
    need(all(math.isfinite(q)for a in m for q in a) and r.determinant()>0 and all(abs(a.length-1)<1e-6 for a in axes) and all(abs(axes[i].dot(axes[j]))<1e-6 for i,j in ((0,1),(0,2),(1,2))),"Eye frame must be orthonormal metres, no reflection")
    return m

def actual_texture(node,uv_name):
    need(node and node.type=="TEX_IMAGE" and node.image and node.image.packed_file is not None,"Explicit packed RGBA texture required")
    if node.inputs["Vector"].is_linked:
        link=node.inputs["Vector"].links[0]
        need(link.from_node.type=="UVMAP" and link.from_node.uv_map==uv_name and link.from_socket.name=="UV","Texture must read exact declared active UV0")
    im=node.image;w,h=im.size
    need(im.channels==4 and 1<=w<=2048 and 1<=h<=2048,"Bounded actual RGBA image required (max 2048²)")
    pixels=np.empty(w*h*4,dtype=np.float32);im.pixels.foreach_get(pixels)
    need(np.isfinite(pixels).all() and np.min(pixels[3::4])>=0. and np.max(pixels[3::4])<=1.,"Texture has invalid alpha")
    return {"name":im.name,"packed_sha256":hashlib.sha256(bytes(im.packed_file.data)).hexdigest(),"extent":[int(w),int(h)],"alpha_min":float(np.min(pixels[3::4])),"alpha_max":float(np.max(pixels[3::4])),"colorspace":im.colorspace_settings.name}

def material_review(o,role,uv_name):
    m=o.data;need(len(m.materials)==1 and m.materials[0] is not None and all(p.material_index==0 for p in m.polygons),"Exactly one independently owned material per patch")
    mat=m.materials[0];kind=mat.get(ALPHA)
    need(mat.get(LAYER)==role and kind in ("OPAQUE","BLEND") and (role!="Sclera" or kind=="OPAQUE"),"Explicit matching patch layer and alpha ownership; sclera must be OPAQUE")
    need(mat.use_nodes and mat.node_tree,"Actual material node graph required")
    outputs=[n for n in mat.node_tree.nodes if n.type=="OUTPUT_MATERIAL" and n.is_active_output]
    need(len(outputs)==1 and outputs[0].inputs["Surface"].is_linked and not outputs[0].inputs["Volume"].is_linked and not outputs[0].inputs["Displacement"].is_linked,"One explicit surface shader required")
    link=outputs[0].inputs["Surface"].links[0];bs=link.from_node
    need(bs.type=="BSDF_PRINCIPLED" and link.from_socket.name=="BSDF","Patch surface must use direct Principled BSDF, no hidden shader mix")
    need(not bs.inputs["Transmission Weight"].is_linked and bs.inputs["Transmission Weight"].default_value==0.,"Unsupported eye transmission in this source gate")
    color=bs.inputs["Base Color"];alpha=bs.inputs["Alpha"];texture=None;texnode=None
    if color.is_linked:
        c=color.links[0];need(c.from_node.type=="TEX_IMAGE" and c.from_socket.name=="Color","Paint color must come directly from actual image texture")
        texnode=c.from_node;texture=actual_texture(texnode,uv_name)
    else:need(all(math.isfinite(x)for x in color.default_value),"Invalid base color")
    if kind=="OPAQUE":
        need(mat.surface_render_method=="DITHERED" and not alpha.is_linked and alpha.default_value==1.,"Opaque layer must have constant alpha 1 and no blend graph")
    else:
        need(role=="Iris" and mat.surface_render_method=="BLENDED" and texnode and alpha.is_linked,"BLEND Iris needs actual textured transparent image material")
        al=alpha.links[0];need(al.from_node==texnode and al.from_socket.name=="Alpha" and texture["alpha_min"]<.99 and texture["alpha_max"]>.01 and texture["alpha_max"]>texture["alpha_min"],"BLEND alpha must use the same actual nonconstant RGBA texture")
    return mat,{"name":mat.name,"candidate_material_role":ROLE,"layer":role,"alpha_mode":kind,"blender_render_method":mat.surface_render_method,"base_color_constant":None if texture else list(color.default_value),"texture":texture}

def patch_review(o,role,frame):
    need(o and o.type=="MESH" and o.mode=="OBJECT" and not o.library and not o.data.library and not o.modifiers and not o.constraints and not o.data.shape_keys and o.animation_data is None and o.data.animation_data is None,"Select explicitly authored static local patch mesh")
    need(o.matrix_world.to_3x3().determinant()>0,"Patch transform must preserve orientation")
    m=o.data;need(9<=len(m.vertices)<=513 and 4<=len(m.polygons)<=512,"Bounded artist patch geometry required")
    inv=frame.inverted();points=[tuple(inv@(o.matrix_world@v.co)) for v in m.vertices]
    need(all(math.isfinite(c)for p in points for c in p),"Nonfinite actual patch geometry")
    attrs=sorted(a.name for a in m.attributes if a.name.startswith(ROW))
    need(2<=len(attrs)<=8 and attrs==[f"{ROW}{i:03d}"for i in range(len(attrs))],"Use contiguous actual edge ring labels 000=outer rim, then interior rows")
    cycles=[];cycle_edges=[];owner={}
    for i,name in enumerate(attrs):
        attr=m.attributes[name];need(attr.domain=="EDGE" and attr.data_type=="INT","Patch row must be explicit EDGE INT marker")
        vs=[int(x.value)for x in attr.data];need(all(q in (0,1)for q in vs),"Invalid role marker")
        chosen={edge(*e.vertices)for e,q in zip(m.edges,vs)if q}
        path=ordered_cycle(chosen);need(4<=len(path)<=64 and not(set(path)&set(owner)),"Rows must have distinct 4–64 actual vertices")
        owner.update({v:i for v in path});cycles.append(path);cycle_edges.append(chosen)
    n=len(cycles[0]);nr=len(cycles);need(all(len(c)==n for c in cycles),"Equal explicit row corner counts required")
    hubs=set(range(len(points)))-set(owner);need(len(hubs)==1,"Artist rows must own all patch vertices except exactly one actual center hub")
    hub=next(iter(hubs));uses=defaultdict(list);graph=defaultdict(set);faces=[];strip_faces=[[] for _ in range(nr-1)];cap=[]
    for p in m.polygons:
        f=tuple(p.vertices);need(len(f) in (3,4) and len(set(f))==len(f) and p.area>1e-14,"Degenerate face or unsupported n-gon")
        need(tuple(sorted(f)) not in {tuple(sorted(q))for q in faces},"Duplicate face")
        faces.append(f)
        for a,b in zip(f,f[1:]+f[:1]):uses[edge(a,b)].append((a,b));graph[a].add(b);graph[b].add(a)
        if hub in f:
            a=[v for v in f if v!=hub];need(len(f)==3 and all(owner[v]==nr-1 for v in a) and edge(*a) in cycle_edges[-1],"Center hub needs actual triangle fan on last row");cap.append(edge(*a))
        else:
            need(len(f)==4,"Interior rows must connect by actual quad strips")
            rs=sorted(set(owner[v]for v in f));need(len(rs)==2 and rs[1]==rs[0]+1 and all(sum(owner[v]==i for v in f)==2 for i in rs),"Quad must join adjacent authored rows two vertices each")
            a,b=rs;u=[v for v in f if owner[v]==a];w=[v for v in f if owner[v]==b]
            need(edge(*u) in cycle_edges[a] and edge(*w) in cycle_edges[b] and edge(*u) in {edge(x,y)for x,y in zip(f,f[1:]+f[:1])} and edge(*w) in {edge(x,y)for x,y in zip(f,f[1:]+f[:1])},"Actual quad does not follow declared edge cycles")
            strip_faces[a].append((edge(*u),edge(*w),f))
    need(set(uses)=={edge(*e.vertices)for e in m.edges} and len(graph)==len(points) and len(component(0,graph))==len(points),"Disconnected or loose patch topology")
    need(all(1<=len(t)<=2 and (len(t)==1 or t[0]==t[1][::-1])for t in uses.values()),"Nonmanifold or inconsistent winding")
    need({e for e,t in uses.items()if len(t)==1}==cycle_edges[0] and len(points)-len(uses)+len(faces)==1,"Actual patch must be one open disk with exact outer rim")
    need(len(cap)==n and set(cap)==cycle_edges[-1],"Incomplete center fan")
    # Derive correspondence from the actual mesh face edges, never nearest
    # positions or ring vertex IDs. Check every artist strip is bijective.
    ordered=[cycles[0]]
    for r,strip in enumerate(strip_faces):
        need(len(strip)==n and {q[0]for q in strip}==cycle_edges[r] and {q[1]for q in strip}==cycle_edges[r+1],"Incomplete authored quad strip")
        links=defaultdict(set)
        for _,_,f in strip:
            for a,b in zip(f,f[1:]+f[:1]):
                if owner[a]!=owner[b]:
                    if owner[a]>owner[b]:a,b=b,a
                    links[a].add(b)
        need(set(links)==set(cycles[r]) and all(len(x)==1 for x in links.values()) and {next(iter(x))for x in links.values()}==set(cycles[r+1]),"Ambiguous actual row correspondence")
        ordered.append([next(iter(links[v]))for v in ordered[-1]])
        need({edge(a,b)for a,b in zip(ordered[-1],ordered[-1][1:]+ordered[-1][:1])}==cycle_edges[r+1],"Actual strip twists row ordering")
    lay=m.uv_layers.active;need(lay and lay.active_render,"Explicit active rendered UV0 required")
    material,mat_record=material_review(o,role,lay.name)
    m.calc_loop_triangles();triangles=[];projected=[];uvs=[]
    for tri in m.loop_triangles:
        v=tuple(tri.vertices);p=tuple(points[i]for i in v)
        q=tuple(tuple(lay.data[i].uv)for i in tri.loops)
        need(cross(*p)>2*METRE_AREA_EPS,"Actual eye patch folded/degenerate against declared outward frame")
        # positive projection alone may hide nearly edge-on faces; explicitly
        # require usable outward margin for this real graph-surface gate.
        from mathutils import Vector
        a,b,c=map(Vector,p);nn=(b-a).cross(c-a)
        need(nn.length>2*METRE_AREA_EPS and nn.normalized().z>.05,"Actual patch triangle nearly edge-on or reversed")
        need(all(math.isfinite(x) and 0<=x<=1 for t in q for x in t) and signed_area(q)>UV_AREA_EPS,"UV0 triangle invalid, folded or outside unit chart")
        triangles.append(p);projected.append(tuple((v[0],v[1])for v in p));uvs.append(q)
    nonoverlap(projected,METRE_AREA_EPS,"Actual projected geometry")
    nonoverlap(uvs,UV_AREA_EPS,"Actual UV0")
    rec={"source_object":o.name,"frame_local_positions":[list(x)for x in points],"ordered_rows":ordered,"hub":hub,"actual_faces":[list(x)for x in faces],"uv0_name":lay.name,"uv0_corners":[list(x.uv)for x in lay.data],"material":mat_record}
    return material,triangles,projected,{"object":o.name,"source_sha256":canonical(rec),"uv0_sha256":canonical({"name":lay.name,"corners":rec["uv0_corners"],"faces":rec["actual_faces"]}),"material":mat_record,"rows":nr,"rim_vertices":n,"vertices":len(points),"triangles":len(triangles),"outer_boundary_edges":n,"projected_nonadjacent_interior_overlap":0,"uv0_interior_overlap":0}

def review_pair(sclera,iris,frame,min_depth,max_depth):
    need(sclera and iris and sclera!=iris and frame not in (sclera,iris),"Choose two distinct actual authored layer meshes and one frame")
    need(.00001<=min_depth<=.003 and min_depth<max_depth<=.008,"Explicit depth margin min/max (metres) within source review bounds required")
    m=frame_matrix(frame)
    sm,st,sproj,sr=patch_review(sclera,"Sclera",m);im,it,iproj,ir=patch_review(iris,"Iris",m)
    need(sm!=im,"Sclera and iris must own distinct materials")
    shared_scenes=set(sclera.users_scene)&set(iris.users_scene)&set(frame.users_scene)
    need(shared_scenes,"Both source layers and explicit frame must belong to one common scene")
    for scene in shared_scenes:
        need(not any(o not in (sclera,iris) and o.type=="MESH" and (sm in list(o.data.materials) or im in list(o.data.materials)) for o in scene.objects),"Layer material shared by another mesh; independent paint ownership required")
    boxes=[bbox(q)for q in sproj];low=float("inf");high=-float("inf");tested=0;total=0.
    for tri,p in zip(it,iproj):
        b=bbox(p);covered=0.;expected=area(p)
        for base,q,box in zip(st,sproj,boxes):
            if not box_overlaps(b,box):continue
            clip=intersect(p,q);a=area(clip)
            if a<=METRE_AREA_EPS*1e-3:continue
            covered+=a;tested+=1
            # Both are actual affine triangle surfaces; difference extrema
            # occur at intersection polygon vertices, not only source points.
            for v in clip:
                gap=lifted_z(tri,v)-lifted_z(base,v);low=min(low,gap);high=max(high,gap)
        need(abs(covered-expected)<=max(METRE_AREA_EPS,expected*1e-6),"Iris footprint is not fully supported by actual sclera projection")
        total+=covered
    need(tested>0 and low>=min_depth and high<=max_depth,"Actual iris/sclera depth margin violated (crossing or floating layer)")
    return {"schema":"fate.artist.eye-patch-review.v1","frame_name":frame.name,"frame_world_matrix":[list(x)for x in m],"sclera":sr,"iris":ir,"overlap_intersection_polygons_checked":tested,"iris_supported_projected_area_m2":total,"minimum_actual_layer_depth_m":low,"maximum_actual_layer_depth_m":high,"required_min_m":min_depth,"required_max_m":max_depth,"neutral_layer_geometry_verified":True,"uv0_and_material_ownership_verified":True,"eye_lid_coverage_reviewed":False,"eye_collision_proxy_reviewed":False,"oblique_visual_reviewed":False,"rig_accepted":False,"art_accepted":False,"native_signed":False}

class FATEEYE_PATCH_OT_mark( bpy.types.Operator):
    bl_idname="fate_eye_patch.mark_row";bl_label="Mark selected patch edge row";bl_options={"REGISTER","UNDO"}
    def execute(self,ctx):
        try:
            o=ctx.active_object;need(o and o.type=="MESH" and o.mode=="EDIT" and tuple(ctx.tool_settings.mesh_select_mode)==(False,True,False),"Select one explicit loop in mesh Edge Edit Mode")
            bm=bmesh.from_edit_mesh(o.data);bm.verts.index_update();bm.edges.index_update()
            chosen=[e for e in bm.edges if e.select and not e.hide];ordered_cycle([edge(*(v.index for v in e.verts))for e in chosen])
            layer=bm.edges.layers.int.get(f"{ROW}{ctx.scene.fate_eye_patch_row:03d}") or bm.edges.layers.int.new(f"{ROW}{ctx.scene.fate_eye_patch_row:03d}")
            for e in bm.edges:e[layer]=int(e in chosen)
            bmesh.update_edit_mesh(o.data,loop_triangles=False,destructive=False);return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}

class FATEEYE_PATCH_OT_tag( bpy.types.Operator):
    bl_idname="fate_eye_patch.tag_material";bl_label="Tag explicit material layer";bl_options={"REGISTER","UNDO"}
    def execute(self,ctx):
        try:
            o=ctx.active_object;need(o and o.type=="MESH" and o.mode=="OBJECT" and len(o.data.materials)==1 and o.data.materials[0],"Choose one authored patch/material in Object Mode")
            m=o.data.materials[0];source=ctx.scene.fate_eye_patch_role;alpha=ctx.scene.fate_eye_patch_alpha
            need(source!="Sclera" or alpha=="OPAQUE","Sclera must be OPAQUE")
            need(m.get(LAYER) in (None,source) and m.get(ALPHA) in (None,alpha),"Conflicting existing layer tag; review a new independent material")
            need(not any(other!=o and other.type=="MESH" and m in list(other.data.materials)for other in ctx.scene.objects),"Patch material is shared; create independent material first")
            m[LAYER]=source;m[ALPHA]=alpha
            self.report({"INFO"},"Source metadata only; actual shader/UV reviewed separately");return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}

def scene_review(sc):return review_pair(sc.fate_eye_patch_sclera,sc.fate_eye_patch_iris,sc.fate_eye_patch_frame,sc.fate_eye_patch_min_depth,sc.fate_eye_patch_max_depth)
class FATEEYE_PATCH_OT_review(bpy.types.Operator):
    bl_idname="fate_eye_patch.review";bl_label="Review actual eye layer patches"
    def execute(self,ctx):
        try:
            r=scene_review(ctx.scene);self.report({"INFO"},f"Actual neutral depth {r['minimum_actual_layer_depth_m']*1000:.2f}–{r['maximum_actual_layer_depth_m']*1000:.2f}mm; no art/rig/runtime approval");return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEEYE_PATCH_OT_export(bpy.types.Operator):
    bl_idname="fate_eye_patch.export_review";bl_label="Export draft eye layer receipt"
    filepath:StringProperty(subtype="FILE_PATH")
    def invoke(self,ctx,event):ctx.window_manager.fileselect_add(self);return {"RUNNING_MODAL"}
    def execute(self,ctx):
        try:
            r=scene_review(ctx.scene);p=Path(bpy.path.abspath(self.filepath));need(p.suffix==".json" and p.parent.is_dir(),"New JSON path in existing folder required")
            with p.open("x",encoding="utf-8")as f:json.dump(r,f,sort_keys=True,indent=2);f.write("\n")
            return {"FINISHED"}
        except (ValueError,OSError) as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEEYE_PATCH_PT_panel(bpy.types.Panel):
    bl_idname="FATEEYE_PATCH_PT_panel";bl_label="Fate Artist Eye Patches (opt-in)";bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Retopo"
    def draw(self,ctx):
        l=self.layout;l.label(text="Author actual curved disk meshes; no auto eye.")
        l.prop(ctx.scene,"fate_eye_patch_row");l.operator("fate_eye_patch.mark_row")
        l.prop(ctx.scene,"fate_eye_patch_role");l.prop(ctx.scene,"fate_eye_patch_alpha");l.operator("fate_eye_patch.tag_material")
        for p in ("sclera","iris","frame","min_depth","max_depth"):l.prop(ctx.scene,"fate_eye_patch_"+p)
        l.label(text="Explicit frame +Z outward, +X across eye.")
        l.operator("fate_eye_patch.review");l.operator("fate_eye_patch.export_review")
        l.label(text="Neutral layer only; eyelid/rig/art/native separate.")
CLASSES=(FATEEYE_PATCH_OT_mark,FATEEYE_PATCH_OT_tag,FATEEYE_PATCH_OT_review,FATEEYE_PATCH_OT_export,FATEEYE_PATCH_PT_panel)
def register():
    need(not any(hasattr(bpy.types,c.__name__)for c in CLASSES) and not hasattr(bpy.types.Scene,"fate_eye_patch_sclera"),"Eye patch companion already registered")
    for c in CLASSES:bpy.utils.register_class(c)
    sc=bpy.types.Scene
    sc.fate_eye_patch_sclera=PointerProperty(name="Authored sclera",type=bpy.types.Object,poll=lambda s,o:o.type=="MESH")
    sc.fate_eye_patch_iris=PointerProperty(name="Authored iris",type=bpy.types.Object,poll=lambda s,o:o.type=="MESH")
    sc.fate_eye_patch_frame=PointerProperty(name="Explicit eye frame",type=bpy.types.Object,poll=lambda s,o:o.type=="EMPTY")
    sc.fate_eye_patch_min_depth=FloatProperty(name="Min layer depth (m)",default=.0001,min=.00001,max=.003,precision=5)
    sc.fate_eye_patch_max_depth=FloatProperty(name="Max layer depth (m)",default=.003,min=.00002,max=.008,precision=5)
    sc.fate_eye_patch_row=IntProperty(name="Ordered row (0 outer rim)",default=0,min=0,max=7)
    sc.fate_eye_patch_role=EnumProperty(items=(("Sclera","Sclera","Opaque underlying surface"),("Iris","Iris","Independent front pigment surface")))
    sc.fate_eye_patch_alpha=EnumProperty(items=(("OPAQUE","Opaque","Constant alpha one"),("BLEND","Blend","Actual RGBA texture alpha")))
def unregister():
    for p in ("sclera","iris","frame","min_depth","max_depth","row","role","alpha"):delattr(bpy.types.Scene,"fate_eye_patch_"+p)
    for c in reversed(CLASSES):bpy.utils.unregister_class(c)
