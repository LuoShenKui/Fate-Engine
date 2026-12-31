"""One actual artist surface-conforming layered prototype on clean Bob03,
with independently reviewed FaceStyle01+V2 eye material diagnostic.
No old hair, no user pixels, no native signature or art admission.
"""
import bpy,sys,json,hashlib,math
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree
source,primary_source,primary_receipt,pigment_dir,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
sys.path.insert(0,str(Path(__file__).parent));import primary_flow_loft as flow
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(c,msg):
    if not c:raise ValueError(msg)
before=sha(source);psha=sha(primary_source)
need(before=="383173754c98522954c7320c96f5eb04a1f820b673562aa0a277918a30a59056","wrong combined face/eye study")
r=json.loads(primary_receipt.read_text());need(psha==r["blend_sha256"] and r["strict_source_gate_pass"],"Only clean Bob03 primary source")
pig=json.loads((pigment_dir/"receipt.json").read_text())
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);scene=bpy.context.scene
body=scene.objects["Fate_Artist_CC0_Adult_ConnectedBody_Draft"];eyes=[scene.objects["Fate_Artist_CC0_Eye_"+s+"_Draft"]for s in ("L","R")];objects=[body]+eyes
def body_digest():
    return flow.digest([{"name":o.name,"matrix":[list(r)for r in o.matrix_world],"faces":[list(p.vertices)for p in o.data.polygons],
                         "mat_indices":[p.material_index for p in o.data.polygons],"materials":[m.name for m in o.data.materials],
                         "uv":{l.name:[list(q.uv)for q in l.data]for l in o.data.uv_layers},
                         "keys":{k.name:{"value":float(k.value),"coords":[list(v.co)for v in k.data]}for k in o.data.shape_keys.key_blocks}}
                         for o in objects])
original=body_digest()
names=("Artist_Primary_Bob03_Draft",)+tuple("Primary.Left.%02d"%i for i in range(6))+tuple("Primary.Right.%02d"%i for i in range(6))+("Primary.SharedRear",)
need(all(n not in bpy.data.objects for n in names),"Unexpected primary source collision")
collection=bpy.data.collections.new("Bob05 Original Connected Primary");scene.collection.children.link(collection)
with bpy.data.libraries.load(str(primary_source),link=False)as(src,dst):
    need(set(names)<=set(src.objects),"Primary source names mismatch");dst.objects=list(names)
for name,o in zip(names,dst.objects):
    need(o and o.name==name,"Exact primary append name mismatch");collection.objects.link(o)
bpy.context.view_layer.update()
primary=scene.objects[names[0]];rear=scene.objects["Primary.SharedRear"]
left=[scene.objects["Primary.Left.%02d"%i]for i in range(6)]+[rear]
right=[scene.objects["Primary.Right.%02d"%i]for i in range(6)]+[rear]
cams={side:[r["stable_panel_allocations"][f"HairPrimary.{side}.{i:02d}"]["camber_m"]for i in range(6)]for side in ("left","right")}
lofted=flow.loft(left,right,cams);V,F,owners,_,panel,_,_,grid=lofted
need(len(primary.data.vertices)==len(V) and len(primary.data.polygons)==len(F) and
     all((a.co-b).length<1e-6 for a,b in zip(primary.data.vertices,V)) and
     all(tuple(p.vertices)==f for p,f in zip(primary.data.polygons,F)),"Primary reconstruction not exact")
def eval_tri(o):
    dg=bpy.context.evaluated_depsgraph_get();e=o.evaluated_get(dg);m=e.to_mesh();m.calc_loop_triangles()
    v=[e.matrix_world@x.co for x in m.vertices];t=[tuple(x.vertices)for x in m.loop_triangles];e.to_mesh_clear();return v,t
BV,BT=eval_tri(body);BT=[t for t in BT if max(BV[j].z for j in t)>=1.27]
body_tree=BVHTree.FromPolygons(BV,BT,all_triangles=True)
eye_trees=[BVHTree.FromPolygons(*eval_tri(o),all_triangles=True)for o in eyes]
PV,PT=eval_tri(primary);ptree=BVHTree.FromPolygons(PV,PT,all_triangles=True)
prtree=BVHTree.FromPolygons(V,flow.triangles(V,F),all_triangles=True)
primary_audits=[]
for vv,tt in ((V,flow.triangles(V,F)),(PV,PT)):
    a=flow.contact_audit(vv,tt,body_tree,eye_trees);a.pop("tree");primary_audits.append(a)
# Source chart: actual connected Bob03 loft quad correspondence.
# Longitudinal v goes part→hem, cross u front→rear on each side.
R=grid["rows"];C=grid["columns_each_side"];SUB=4;PER=(R-1)*(C-1)
def raw_chart(side,u,v):
    u=max(0.,min(C-1.,u));v=max(0.,min(R-1.,v))
    c=min(C-2,int(u));rr=min(R-2,int(v));fu=u-c;fv=v-rr;j=c//SUB;q=c%SUB
    n=(0 if side=="left" else PER)+(j*(R-1)+rr)*SUB+q
    f=F[n]if side=="left"else tuple(reversed(F[n]))
    a,b,c,d=[V[x]for x in f]
    return a.lerp(b,fu).lerp(d.lerp(c,fu),fv)
def smooth(t):return max(0.,min(1.,t))**2*(3-2*max(0.,min(1.,t)))
def actual_surface(side,u,v):
    p=raw_chart(side,u,v)
    loc,n,i,d=ptree.find_nearest(p);need(loc is not None and d<.012,"Lost exact primary surface correspondence")
    # A small hero fringe extension over actual scalp beyond visible front
    # hairline. Only on explicitly authored u<0 guide region, not a floating
    # spline. Blend across physically adjacent edge and actual skull.
    if u<0:
        edge=raw_chart(side,0,v);near=raw_chart(side,1,v)
        ext=edge+(edge-near)*(-u)
        b,bn,ii,gap=body_tree.find_nearest(ext)
        need(b is not None and gap<.035 and b.z>1.47,"Front sweep not supported by actual face/scalp")
        f=smooth(-u/1.5)
        # Stay outside actual source: authored continuation is scalp
        # surface plus a few mm along real normal, not a guessed ellipse.
        loc=loc.lerp(b+bn*.004,f);n=n.lerp(bn,f).normalized()
    if v>R-1:
        end=raw_chart(side,u,R-1);prev=raw_chart(side,u,R-2)
        tangent=(end-prev)
        loc+=tangent*(v-(R-1))
        inward=Vector((-loc.x,-(loc.y+.048),0)).normalized()
        loc+=inward*(.0008*(v-(R-1)))
    return loc,n,int(i)
# Artist controls in actual connected hair chart (v,u,half-width,height m).
# Seven deliberately distinct broad clumps, a real side sweep across the
# front hairline, tapered and gently turned-in lower ends, not 11 free
# floating sheets. All actual cross sections project onto the primary
# rather than tangent arches.
LOCKS={
"Sweep.hero":("left",[(3,1.4,.45,.001),(10,1.0,1.20,.004),(16,.25,1.5,.0045),(22,-1.45,1.55,.0045),(27,-.75,1.05,.0035),(30,.8,.70,.0035),(35,1.2,.85,.003),(40.9,.9,.20,.002)]),
"Sweep.crown":("left",[(3,4.2,.40,.001),(10,4.5,1.4,.004),(19,5.4,1.65,.005),(29,6.3,1.45,.004),(38,6.4,.7,.003),(41.1,6.3,.18,.002)]),
"Left.temple":("left",[(5,8.8,.45,.001),(14,9.2,1.5,.004),(24,9.8,1.45,.0045),(33,9.1,1.0,.003),(40.8,8.4,.22,.002)]),
"Left.back":("left",[(4,15.6,.45,.001),(13,15.5,1.6,.004),(22,16.8,1.7,.0045),(33,17.3,1.35,.0037),(41.2,16.5,.24,.002)]),
"Right.front":("right",[(3,1.35,.4,.001),(12,1.6,1.45,.004),(22,1.45,1.35,.0037),(32,1.45,1.0,.0035),(40.7,2.0,.20,.002)]),
"Right.flow":("right",[(4,7.2,.45,.001),(13,7.9,1.65,.004),(23,8.8,1.65,.0048),(33,9.3,1.2,.0035),(41.0,9.0,.22,.002)]),
"Right.back":("right",[(4,17.3,.5,.001),(13,17.8,1.7,.004),(23,19.0,1.7,.0048),(33,20.0,1.25,.0035),(41.2,19.1,.25,.002)])}
def samples(rows,n=6):
    result=[]
    for i,(a,b)in enumerate(zip(rows,rows[1:])):
        for j in range(n+1):
            if i and not j:continue
            t=j/n;s=smooth(t)
            # Longitudinal flow monotonic; artist widths/shape transition
            # smoothly between manually declared actual chart controls.
            result.append((a[0]*(1-t)+b[0]*t,*(a[k]*(1-s)+b[k]*s for k in range(1,4))))
    return result
def actual_pigment(name,path,expected):
    need(sha(path)==expected,"Pigment digest mismatch")
    im=bpy.data.images.load(str(path),check_existing=False);im.name=name
    im.colorspace_settings.name="sRGB";im.pack()
    need(hashlib.sha256(bytes(im.packed_file.data)).hexdigest()==expected,"Packed pigment not byte exact")
    return im
PIMG=actual_pigment("Bob05_Artist_PrimaryPigment",pigment_dir/"bob05-primary-pigment.png",pig["primary_sha256"])
SIMG=actual_pigment("Bob05_Artist_LayerPigment",pigment_dir/"bob05-layer-pigment.png",pig["secondary_sha256"])
def bind_pigment(mat,img):
    mat.use_nodes=True;nodes=mat.node_tree.nodes
    tex=nodes.new("ShaderNodeTexImage");tex.image=img;tex.name="Actual Artist Pigment";tex.interpolation='Linear'
    nodes.active=tex
    for n in nodes:n.select=False
    tex.select=True
    shader=next((n for n in nodes if n.type=="BSDF_PRINCIPLED"),None)
    if shader:mat.node_tree.links.new(tex.outputs["Color"],shader.inputs["Base Color"]);shader.inputs["Roughness"].default_value=.72
for mat in primary.data.materials:bind_pigment(mat,PIMG)
layer_coll=bpy.data.collections.new("Bob05 surface-conforming actual artist clumps");scene.collection.children.link(layer_coll)
guide_coll=bpy.data.collections.new("Bob05 editable actual projected guides");scene.collection.children.link(guide_coll)
trees=[];names2=[];audits=[];roots=[];layer_objects=[]
def guide_curve(name,points,spec):
    data=bpy.data.curves.new("Bob05Guide_"+name,"CURVE");data.dimensions="3D";s=data.splines.new("BEZIER");s.bezier_points.add(len(points)-1)
    for k,p in zip(s.bezier_points,points):
        k.co=p;k.handle_left_type="AUTO";k.handle_right_type="AUTO"
    o=bpy.data.objects.new("Bob05Guide_"+name,data);guide_coll.objects.link(o)
    o["FateSurfaceClumpGuide"]=name;o["actual_primary_chart_controls"]=json.dumps(spec);o.hide_render=True;o.hide_set(True)
for name,(side,rows)in LOCKS.items():
    path=samples(rows);verts=[];uv=[];faces=[];root_triangles=[];center_points=[];outside=0
    x,y,w,h=pig["secondary"][name]["rect_px"];pad=12
    need(x+w<=1024 and y+h<=1024,"paint rect overflow")
    for i,(v,u,hw,height)in enumerate(path):
        for j in range(5):
            q=-1+j*.5;cu=u+q*hw
            loc,n,idx=actual_surface(side,cu,v)
            # Flush root and close edge, broad raised cross-section middle,
            # no unsupported tangent ribbon. Actual mesh follows the exact
            # evaluated primary (or explicit scalp continuation at front).
            offset=.0013+height*(1-q*q)**1.5
            loc+=n*offset;verts.append(loc)
            if cu<0 or v>R-1:outside+=1
            if i==0:root_triangles.append(idx)
            if j==2 and i%6==0:center_points.append(loc)
            uu=(j/4 if side=="left"else 1-j/4)
            uv.append(((x+pad+(w-2*pad)*uu)/1024,(y+pad+(h-2*pad)*i/(len(path)-1))/1024))
    for i in range(len(path)-1):
        for j in range(4):
            a=i*5+j;f=(a,a+1,a+6,a+5)
            faces.append(f if side=="left"else tuple(reversed(f)))
    t=flow.triangles(verts,faces);audit=flow.audit_topology(verts,faces)
    a=flow.contact_audit(verts,t,body_tree,eye_trees);tree=a.pop("tree")
    primary_hits=tree.overlap(ptree);raw_hits=tree.overlap(prtree)
    gaps=[ptree.find_nearest(v)[3]for v in verts[:5]]
    extent=max((ptree.find_nearest(v)[3]for v in verts),default=0)
    audit.update(a);audit.update({"lock_id":name,"primary_evaluated_triangle_pairs":len(primary_hits),"primary_raw_triangle_pairs":len(raw_hits),
                                  "root_max_actual_primary_gap_m":max(gaps),"max_distance_to_primary_m":extent,
                                  "explicit_front_or_hem_continuation_vertices":outside})
    audits.append(audit);trees.append(tree);names2.append(name)
    need(max(gaps)<=.006,"Clump root detached from actual primary "+name)
    mesh=bpy.data.meshes.new("Bob05Layer_"+name);mesh.from_pydata(verts,[],faces);mesh.update()
    mat=bpy.data.materials.new("HairLayer."+name);mat["FateHairRole"]="HairDetail";mat.diffuse_color=(.12,.068,.052,1.);bind_pigment(mat,SIMG);mesh.materials.append(mat)
    layer=mesh.uv_layers.new(name="Fate_HairLayer_UV0")
    for p in mesh.polygons:
        p.use_smooth=True
        for i in p.loop_indices:layer.data[i].uv=uv[mesh.loops[i].vertex_index]
        q=[layer.data[i].uv for i in p.loop_indices]
        need(sum(q[i].x*q[(i+1)%4].y-q[(i+1)%4].x*q[i].y for i in range(4))*.5>1e-10,"Incorrect layered UV winding")
    o=bpy.data.objects.new("Bob05Layer_"+name,mesh);layer_coll.objects.link(o);o["FateLayeredHairDraft"]=name;o.color=(.155,.098,.074,1.);layer_objects.append(o)
    guide_curve(name,center_points,[side,rows]);roots.append({"lock_id":name,"root_actual_primary_triangle_indices":root_triangles})
pairs=[]
for i,a in enumerate(trees):
    for j,b in enumerate(trees[i+1:],i+1):
        hits=a.overlap(b)
        if hits:pairs.append({"a":names2[i],"b":names2[j],"triangle_pairs":len(hits)})
strict=(all(not r[k] for r in primary_audits for k in ("body_triangle_pairs","eye_triangle_pairs","nonadjacent_self_pairs")) and
        not pairs and all(not r[k] for r in audits for k in ("bad_quads","body_triangle_pairs","eye_triangle_pairs","nonadjacent_self_pairs",
        "primary_evaluated_triangle_pairs","primary_raw_triangle_pairs")))
for o in left+right:o.hide_set(True);o.hide_render=True
for o in layer_objects:o["review_status"]="DRAFT_STRUCTURAL_PASS"if strict else"REJECTED_CONTACT_OR_GEOMETRY"
need(body_digest()==original and sha(source)==before and sha(primary_source)==psha,"Combined face/eye or primary input modified")
path=out/"Fate-Adult-Bob05-Layered-Combined-UNAPPROVED.blend";bpy.ops.wm.save_as_mainfile(filepath=str(path),compress=True)
receipt={"source_combined_face_eye_sha256":before,"primary_source_sha256":psha,"source_body_eye_geometry_material_uv_unchanged":True,
        "source_body_eye_digest":original,"strict_source_gate_pass":strict,"primary_object":primary.name,"actual_layer_objects":[o.name for o in layer_objects],
        "actual_primary_contacts":primary_audits,"manual_actual_primary_chart_paths":LOCKS,"actual_layer_audit":audits,
        "root_witnesses":roots,"interlayer_pairs":pairs,"actual_primary_pigment_sha256":pig["primary_sha256"],
        "actual_layer_pigment_sha256":pig["secondary_sha256"],"blend_sha256":sha(path),"art_accepted":False,"runtime_accepted":False}
(out/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
print(json.dumps({"strict":strict,"primary":primary_audits,"layers":audits,"pairs":pairs,"blend_sha256":receipt["blend_sha256"]},indent=2))
