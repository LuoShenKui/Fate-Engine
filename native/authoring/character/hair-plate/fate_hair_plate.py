"""Fate artist-owned open hair plates. Source curves only; no rig/asset admission."""
bl_info={"name":"Fate Hair Plates","author":"Fate Engine","version":(0,1,0),"blender":(4,3,0),"location":"3D View > Fate Hair","category":"Object"}
import bpy, math, json, hashlib
from pathlib import Path
from mathutils import Vector, Quaternion
from mathutils.bvhtree import BVHTree
from bpy.props import PointerProperty, FloatProperty, FloatVectorProperty, EnumProperty, IntProperty, StringProperty

SOURCE="Fate_HairPlate_source"
PREVIEW="Fate_HairPlate_preview"
VERSION=1
ROLE=(("HairBase","Hair base","Broad outer plates"),("HairDetail","Hair detail","Independent face framing plates"))
def require(ok,msg):
    if not ok: raise ValueError(msg)
def digest(x):
    return hashlib.sha256(json.dumps(x,sort_keys=True,separators=(",",":"),allow_nan=False).encode()).hexdigest()
def vec(v):return [float(x) for x in v]
def finite(v):return all(math.isfinite(float(x)) for x in v)
def mat(o):return [vec(r) for r in o.matrix_world]
def identity_scale(o):
    m=o.matrix_world.to_3x3()
    cs=[m.col[i] for i in range(3)]
    require(all(abs(c.length-1)<1e-5 for c in cs) and all(abs(cs[i].dot(cs[j]))<1e-5 for i,j in ((0,1),(1,2),(0,2))) and m.determinant()>0,
            "Apply scale/shear and remove reflection (metres required)")
def mesh_snapshot(o):
    require(o and o.type=="MESH" and not o.modifiers and not o.data.shape_keys and not o.constraints and o.animation_data is None,"Scalp must be explicit neutral static mesh without modifiers, shape keys, constraints or animation")
    identity_scale(o)
    m=o.data;m.calc_loop_triangles()
    v=[o.matrix_world@x.co for x in m.vertices]; t=[tuple(x.vertices) for x in m.loop_triangles]
    require(v and t and len(v)<=200000 and len(t)<=400000 and all(finite(x) for x in v),"Scalp geometry missing, nonfinite, or too large")
    require(all((v[b]-v[a]).cross(v[c]-v[a]).length>1e-10 for a,b,c in t),"Degenerate scalp triangle")
    return v,t,digest({"name":o.name,"matrix":mat(o),"vertices":[vec(x) for x in v],"triangles":t})
def bezier(a,b,t):
    p0,p1,p2,p3=a.co,a.handle_right,b.handle_left,b.co
    p=(1-t)**3*p0+3*(1-t)**2*t*p1+3*(1-t)*t*t*p2+t**3*p3
    d=3*(1-t)**2*(p1-p0)+6*(1-t)*t*(p2-p1)+3*t*t*(p3-p2)
    return p,d
def curve_snapshot(o):
    require(o.type=="CURVE" and o.get(SOURCE)==VERSION and len(o.data.splines)==1,"Select tagged single Bezier source curves")
    identity_scale(o)
    require(not o.modifiers and not o.constraints and o.animation_data is None and o.data.animation_data is None and not o.data.shape_keys,"Source must be static, unmodified and unconstrained")
    s=o.data.splines[0]
    require(s.type=="BEZIER" and not s.use_cyclic_u and 3<=len(s.bezier_points)<=20,"Open Bezier curve with 3–20 knots required")
    p=o.fate_hair_plate
    rows=[{"co":vec(k.co),"left":vec(k.handle_left),"right":vec(k.handle_right),"radius":float(k.radius),"tilt":float(k.tilt)} for k in s.bezier_points]
    require(all(finite(k["co"]+k["left"]+k["right"]+[k["radius"],k["tilt"]]) and .05<=k["radius"]<=4 and abs(k["tilt"])<=math.pi*2 for k in rows),"Knot width and twist must be finite and in range")
    require(.005<=p.width_m<=.15 and 0<=p.camber_ratio<=.35 and finite(p.root_axis) and Vector(p.root_axis).length>.5,"Invalid width, camber, or root axis")
    require(p.material is not None and p.material.get("FateHairRole")==p.role,"Choose an explicit material with matching FateHairRole")
    return {"name":o.name,"matrix":mat(o),"knots":rows,"width_m":p.width_m,"camber_ratio":p.camber_ratio,"root_axis":vec(p.root_axis),"role":p.role,"material":p.material.name,"subdivisions":p.subdivisions}
def make_plate(o):
    d=curve_snapshot(o);m=o.matrix_world;rot=m.to_3x3();points=o.data.splines[0].bezier_points
    samples=[]
    for i,(a,b) in enumerate(zip(points,points[1:])):
        for j in range(d["subdivisions"]+1):
            if i and j==0:continue
            t=j/d["subdivisions"];p,tan=bezier(a,b,t)
            require(tan.length>1e-6,"Zero tangent: edit control handles")
            samples.append((m@p,(rot@tan).normalized(),(1-t)*a.radius+t*b.radius,(1-t)*a.tilt+t*b.tilt))
    axis=rot@Vector(d["root_axis"]);tan=samples[0][1];axis=axis-tan*axis.dot(tan)
    require(axis.length>.15,"Root width axis parallel to curve tangent")
    axis.normalize()
    vertices=[];lengths=[0.];previous_tan=tan
    for i,(center,tan,radius,twist) in enumerate(samples):
        if i:
            require(previous_tan.dot(tan)>-.9,"Abrupt tangent reversal")
            axis=previous_tan.rotation_difference(tan)@axis
            axis=(axis-tan*axis.dot(tan)).normalized()
            ds=(center-samples[i-1][0]).length
            require(.0001<ds<.12,"Degenerate or overlong sampled segment")
            lengths.append(lengths[-1]+ds)
        widthaxis=Quaternion(tan,twist)@axis
        normal=tan.cross(widthaxis).normalized()
        w=d["width_m"]*radius
        require(.001<=w<=.24,"Sampled full width outside 1–240mm")
        for u in (-1.,-.5,0.,.5,1.):
            vertices.append(center+widthaxis*(u*w*.5)+normal*((1-u*u)*w*d["camber_ratio"]))
        previous_tan=tan
    require(lengths[-1]<1.2,"Plate exceeds 1.2m")
    faces=[];rows=len(samples)
    for r in range(rows-1):
        for c in range(4):
            a=r*5+c;faces.append((a,a+1,a+6,a+5))
    local_uv=[(c/4,lengths[r]/lengths[-1]) for r in range(rows) for c in range(5)]
    # All four boundaries are marked by exact topological edge ownership.
    boundary={tuple(sorted((i,i+1))) for i in range(4)}|{tuple(sorted(((rows-1)*5+i,(rows-1)*5+i+1))) for i in range(4)}
    boundary|={tuple(sorted((r*5+c,(r+1)*5+c))) for r in range(rows-1) for c in (0,4)}
    return d,vertices,faces,local_uv,boundary
def triangle_list(faces):
    out=[]
    for a,b,c,d in faces:out += [(a,b,c),(a,c,d)]
    return out
def projections(v):
    res={}
    for label,angle in (("front",0),("quarter",math.pi/4),("side",math.pi/2),("rear",math.pi)):
        xs=[p.x*math.cos(angle)-p.y*math.sin(angle) for p in v];zs=[p.z for p in v]
        res[label]={"width_m":max(xs)-min(xs),"height_m":max(zs)-min(zs),"bounds_m":[min(xs),min(zs),max(xs),max(zs)]}
    return res
def plate_geometry(o,scalp,tree,root_tol):
    d,v,f,uv,seams=make_plate(o);tri=triangle_list(f)
    require(all(finite(p) for p in v),"Nonfinite generated geometry")
    # Same quad must retain orientation across its diagonal; open boundaries legal.
    for i in range(0,len(tri),2):
        a,b,c=tri[i];x,y,z=tri[i+1]
        n=(v[b]-v[a]).cross(v[c]-v[a]);q=(v[y]-v[x]).cross(v[z]-v[x])
        require(n.length>1e-9 and q.length>1e-9 and n.normalized().dot(q.normalized())>.25,"Collapsed or folded plate quad")
    bvh=BVHTree.FromPolygons(v,tri,all_triangles=True)
    self_hits={(i,j) for i,j in bvh.overlap(bvh) if i<j and not(set(tri[i])&set(tri[j]))}
    require(not self_hits,"Nonadjacent plate self overlap")
    root=[tree.find_nearest(p) for p in v[:5]]
    require(all(t[0] is not None and t[3]<=root_tol for t in root),"Root edge/center misses explicit scalp tolerance")
    scalp_hits=[(i,j) for i,j in bvh.overlap(tree) if i//8>0]
    require(not scalp_hits,"Non-root plate intersects scalp (only first row interval exempt)")
    # Open authored sheets. Pair contacts are handled at assembly, not hidden.
    return d,v,f,uv,seams,bvh,{"name":o.name,"role":d["role"],"material":d["material"],"root_max_gap_m":max(t[3] for t in root),"root_triangle_indices":[t[2] for t in root],"vertices":len(v),"quads":len(f),"nonadjacent_self_overlap":len(self_hits),"nonroot_scalp_overlap":len(scalp_hits),"silhouette":projections(v),"uv_seam_edges":len(seams)}
def snapshot(scene,curves):
    scalp=scene.fate_hair_scalp;v,t,h=mesh_snapshot(scalp);tol=scene.fate_hair_root_tolerance
    require(.001<=tol<=.008,"Root tolerance must be 1–8mm")
    require(1<=len(curves)<=16 and len(set(o.name for o in curves))==len(curves),"Select 1–16 unique source curves")
    tree=BVHTree.FromPolygons(v,t,all_triangles=True)
    plates=[plate_geometry(o,scalp,tree,tol) for o in sorted(curves,key=lambda x:x.name)]
    for i,a in enumerate(plates):
        for b in plates[i+1:]:
            require(not a[5].overlap(b[5]),"Inter-plate intersection: edit artist controls, do not hide contacts")
    data={"version":VERSION,"scalp":scalp.name,"scalp_sha256":h,"root_tolerance_m":tol,"controls":[p[0] for p in plates]}
    return data,plates
def assemble(plates):
    v=[];f=[];seams=set();uv=[];mi=[];materials=[]
    n=len(plates)
    for i,p in enumerate(plates):
        d,pv,pf,pu,ps,_,r=p;k=len(v);v+=pv;f += [tuple(k+x for x in q) for q in pf]
        gutter=.06
        uv += [((i+gutter+u*(1-2*gutter))/n,.02+.96*w) for u,w in pu]
        seams|={tuple(k+x for x in e) for e in ps}
        material=bpy.data.materials[d["material"]]
        if material not in materials: materials.append(material)
        mi += [materials.index(material)]*len(pf)
    return v,f,uv,seams,mi,materials
def build_preview(scene,curves,collection):
    inputs,plates=snapshot(scene,curves)
    v,f,uv,seams,mi,materials=assemble(plates)
    mesh=bpy.data.meshes.new("Fate_HairPlate_Preview");mesh.from_pydata(v,[],f);mesh.update()
    for material in materials:mesh.materials.append(material)
    lay=mesh.uv_layers.new(name="Fate_HairPlate_UV0")
    for p,idx in zip(mesh.polygons,mi):
        p.material_index=idx
        for j in p.loop_indices:lay.data[j].uv=uv[mesh.loops[j].vertex_index]
    for e in mesh.edges:e.use_seam=tuple(sorted(e.vertices)) in seams
    o=bpy.data.objects.new("Fate_HairPlate_Preview",mesh);collection.objects.link(o)
    o[PREVIEW]=VERSION;o["source_names"]=json.dumps([p[0]["name"] for p in plates]);o["source_sha256"]=digest(inputs)
    o["preview_sha256"]=preview_digest(o);o["review_status"]="DRAFT_ONLY"
    return o
def preview_digest(o):
    m=o.data;layer=m.uv_layers.get("Fate_HairPlate_UV0")
    require(layer and m.uv_layers.active==layer,"Exact authored UV0 required")
    return digest({"matrix":mat(o),"v":[vec(x.co) for x in m.vertices],"faces":[list(p.vertices) for p in m.polygons],"uv":[vec(x.uv) for x in layer.data],"seams":[list(e.vertices) for e in m.edges if e.use_seam],"materials":[(x.name,x.get("FateHairRole")) for x in m.materials],"roles":[p.material_index for p in m.polygons]})
def review(scene,o):
    require(o and o.type=="MESH" and o.get(PREVIEW)==VERSION and not o.modifiers and not o.constraints and not o.data.shape_keys and o.animation_data is None,"Select untouched generated preview")
    names=json.loads(o["source_names"]);require(len(names)==len(set(names)) and all(scene.objects.get(n) for n in names),"Source curves absent")
    inputs,plates=snapshot(scene,[scene.objects[n] for n in names])
    require(digest(inputs)==o["source_sha256"],"Stale preview; rebuild after curve or scalp edit")
    require(preview_digest(o)==o["preview_sha256"],"Preview topology/UV/material/seam edited; rebuild from controls")
    vertices,faces,uv,seams,mi,materials=assemble(plates)
    m=o.data;layer=m.uv_layers.active
    require(len(m.vertices)==len(vertices) and len(m.polygons)==len(faces)
            and all((a.co-b).length<1e-6 for a,b in zip(m.vertices,vertices))
            and all(tuple(p.vertices)==q and p.material_index==idx for p,q,idx in zip(m.polygons,faces,mi))
            and list(m.materials)==materials,"Preview does not reproduce source geometry/material")
    require({tuple(sorted(e.vertices)) for e in m.edges if e.use_seam}==seams,"Preview does not reproduce explicit seam ownership")
    require(all((layer.data[i].uv-Vector(uv[m.loops[i].vertex_index])).length<1e-6 for i in range(len(m.loops))),"Preview does not reproduce source UV islands")
    for p in m.polygons:
        q=[layer.data[i].uv for i in p.loop_indices]
        area=sum(q[i].x*q[(i+1)%4].y-q[(i+1)%4].x*q[i].y for i in range(4))*.5
        require(area>1e-9 and all(0<=u<=1 and 0<=v<=1 for u,v in q),"Folded or degenerate paint UV")
    return {"version":VERSION,"kind":"artist_hair_plate_draft","source_sha256":o["source_sha256"],"preview_sha256":o["preview_sha256"],"source":inputs,"plates":[p[6] for p in plates],"uv_material_seam_verified":True,"combined_silhouette":projections([v.co for v in o.data.vertices]),"body_contact_reviewed":False,"art_accepted":False,"rig_accepted":False,"runtime_accepted":False}
class FateHairPlateSettings(bpy.types.PropertyGroup):
    role: EnumProperty(items=ROLE)
    material: PointerProperty(type=bpy.types.Material)
    width_m: FloatProperty(name="Full width at radius 1 (m)",default=.04,min=.005,max=.15,precision=3)
    camber_ratio: FloatProperty(name="Cross-plate camber / width",default=.08,min=0,max=.35)
    root_axis: FloatVectorProperty(name="Initial width axis (curve-local)",default=(1,0,0),size=3)
    subdivisions: IntProperty(name="Samples per segment",default=8,min=4,max=24)
class FATEHAIR_OT_add(bpy.types.Operator):
    bl_idname="fate_hair.add_plate";bl_label="Add editable hair plate";bl_options={"REGISTER","UNDO"}
    def execute(self,context):
        try:
            require(context.mode=="OBJECT","Object mode required")
            scalp=context.scene.fate_hair_scalp;v,t,_=mesh_snapshot(scalp)
            tree=BVHTree.FromPolygons(v,t,all_triangles=True)
            center,normal,idx,dist=tree.find_nearest(context.scene.cursor.location)
            require(center is not None and dist<=.05,"Move cursor within 50mm of scalp root")
            down=Vector((0,0,-1));down-=normal*down.dot(normal)
            require(down.length>.1,"Choose scalp root away from polar tangent singularity")
            down.normalize();axis=normal.cross(down).normalized()
            data=bpy.data.curves.new("Fate_HairPlate_Curve","CURVE");data.dimensions="3D"
            s=data.splines.new("BEZIER");s.bezier_points.add(2)
            for i,k in enumerate(s.bezier_points):
                k.co=center+down*(i*.055)+normal*(i*.012);k.handle_left_type="AUTO";k.handle_right_type="AUTO";k.radius=(.85,1.,.15)[i]
            o=bpy.data.objects.new("Fate_HairPlate",data);context.collection.objects.link(o);o[SOURCE]=VERSION
            o.fate_hair_plate.root_axis=axis
            for x in context.selected_objects:x.select_set(False)
            o.select_set(True);context.view_layer.objects.active=o
            self.report({"INFO"},"Created editable guide. Assign role/material and edit root, handles, radius, tilt.")
            return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAIR_OT_preview(bpy.types.Operator):
    bl_idname="fate_hair.build_preview";bl_label="Build new plate preview";bl_options={"REGISTER","UNDO"}
    def execute(self,context):
        try:
            require(context.mode=="OBJECT","Object mode required")
            o=build_preview(context.scene,list(context.selected_objects),context.collection)
            for x in context.selected_objects:x.select_set(False)
            o.select_set(True);context.view_layer.objects.active=o
            self.report({"INFO"},"New draft preview, sources unchanged.");return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAIR_OT_review(bpy.types.Operator):
    bl_idname="fate_hair.review";bl_label="Audit current draft"
    def execute(self,context):
        try:
            r=review(context.scene,context.object)
            self.report({"INFO"},f'{len(r["plates"])} plates pass source-only geometry/UV gate; art/runtime unapproved')
            return {"FINISHED"}
        except ValueError as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAIR_OT_export_review(bpy.types.Operator):
    bl_idname="fate_hair.export_review";bl_label="Export draft review JSON"
    filepath: StringProperty(subtype="FILE_PATH")
    def invoke(self,context,event):
        context.window_manager.fileselect_add(self);return {"RUNNING_MODAL"}
    def execute(self,context):
        try:
            r=review(context.scene,context.object);p=Path(bpy.path.abspath(self.filepath))
            require(p.suffix==".json" and p.parent.is_dir(),"Choose existing directory and new .json filename")
            with p.open("x",encoding="utf-8") as f:json.dump(r,f,indent=2)
            self.report({"INFO"},"Draft-only review exported");return {"FINISHED"}
        except (ValueError,OSError) as e:self.report({"ERROR"},str(e));return {"CANCELLED"}
class FATEHAIR_PT_panel(bpy.types.Panel):
    bl_label="Fate Hair Plates (draft)";bl_idname="FATEHAIR_PT_panel";bl_space_type="VIEW_3D";bl_region_type="UI";bl_category="Fate Hair"
    def draw(self,context):
        l=self.layout;l.prop(context.scene,"fate_hair_scalp");l.prop(context.scene,"fate_hair_root_tolerance");l.operator("fate_hair.add_plate")
        o=context.object
        if o and o.get(SOURCE)==VERSION:
            p=o.fate_hair_plate
            for k in ("role","material","width_m","camber_ratio","root_axis","subdivisions"):l.prop(p,k)
            l.label(text="Curve edit: radius = taper, tilt = twist.")
        l.operator("fate_hair.build_preview");l.operator("fate_hair.review");l.operator("fate_hair.export_review")
        l.label(text="No skin, physics, signing or art approval.")
CLASSES=(FateHairPlateSettings,FATEHAIR_OT_add,FATEHAIR_OT_preview,FATEHAIR_OT_review,FATEHAIR_OT_export_review,FATEHAIR_PT_panel)
def register():
    require(not any(hasattr(bpy.types,x.__name__) for x in CLASSES) and not hasattr(bpy.types.Object,"fate_hair_plate") and not hasattr(bpy.types.Scene,"fate_hair_scalp") and not hasattr(bpy.types.Scene,"fate_hair_root_tolerance"),"Hair plate module already registered")
    for c in CLASSES:bpy.utils.register_class(c)
    bpy.types.Object.fate_hair_plate=PointerProperty(type=FateHairPlateSettings)
    bpy.types.Scene.fate_hair_scalp=PointerProperty(name="Explicit neutral scalp",type=bpy.types.Object,poll=lambda s,o:o.type=="MESH")
    bpy.types.Scene.fate_hair_root_tolerance=FloatProperty(name="Root tolerance (m)",default=.004,min=.001,max=.008,precision=4)
def unregister():
    del bpy.types.Scene.fate_hair_root_tolerance;del bpy.types.Scene.fate_hair_scalp;del bpy.types.Object.fate_hair_plate
    for c in reversed(CLASSES):bpy.utils.unregister_class(c)
