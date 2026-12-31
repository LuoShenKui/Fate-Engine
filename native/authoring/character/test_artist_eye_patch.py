"""Actual synthetic artist-curved disk mesh fixture, separate cold open. No raster."""
import bpy,sys,json,hashlib,math
from pathlib import Path
import numpy as np
args=sys.argv[sys.argv.index("--")+1:];canonical,own,mode,root=Path(args[0]),Path(args[1]),args[2],Path(args[3])
sys.path.insert(0,str(canonical));sys.path.insert(0,str(own))
import fate_face_retopology_workbench as retopo
import fate_artist_eye_patch as ep
retopo.register();ep.register()
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def check(v,msg="test condition failed"):assert v,msg
def rejects(label,fn,expected,rows):
    try:fn()
    except ValueError as e:
        check(expected in str(e),f"{label}: expected {expected}, got {e}");rows.append({"case":label,"rejected":True,"reason":str(e)})
    else:raise AssertionError(f"{label}: unexpectedly accepted")
def select(o):
    for x in bpy.context.selected_objects:x.select_set(False)
    o.select_set(True);bpy.context.view_layer.objects.active=o
def authored_disk(name,outer,inner,center):
    n=len(outer);points=outer+inner+[center];faces=[(j,(j+1)%n,(j+1)%n+n,j+n)for j in range(n)]+[(2*n,j+n,(j+1)%n+n)for j in range(n)]
    m=bpy.data.meshes.new(name);m.from_pydata(points,[],faces);m.update()
    o=bpy.data.objects.new(name,m);bpy.context.scene.collection.objects.link(o)
    for i in range(2):
        a=m.attributes.new(f"{ep.ROW}{i:03d}","INT","EDGE");wanted={ep.edge(i*n+j,i*n+(j+1)%n)for j in range(n)}
        for e in m.edges:a.data[e.index].value=int(ep.edge(*e.vertices)in wanted)
    # Actual independent Blender loop UVs author fixture only. The reviewed
    # tool never synthesizes UV coordinates or geometric position.
    lay=m.uv_layers.new(name=name+"_ArtistUV0");lay.active_render=True;m.uv_layers.active=lay
    xmin,xmax=min(v[0]for v in points),max(v[0]for v in points);ymin,ymax=min(v[1]for v in points),max(v[1]for v in points)
    for p in m.polygons:
        for i in p.loop_indices:
            x,y,_=points[m.loops[i].vertex_index];lay.data[i].uv=(.05+.9*(x-xmin)/(xmax-xmin),.05+.9*(y-ymin)/(ymax-ymin))
    mat=bpy.data.materials.new(name+"_Material");mat.use_nodes=True
    m.materials.append(mat);return o,mat
def setup():
    bpy.ops.wm.read_factory_settings(use_empty=True);sc=bpy.context.scene
    # Fixed, independently authored 3D synthetic disk rows, not sphere/oval
    # generation and not any full eye/face design.
    outer=[(.017,0.,0),(.012,.006,0),(.001,.009,0),(-.011,.006,0),(-.017,0.,0),(-.010,-.005,0),(.001,-.008,0),(.013,-.004,0)]
    inner=[(.009,0.,.0007),(.006,.0035,.0008),(.001,.005,.0008),(-.005,.0035,.0009),(-.0085,0,.0008),(-.005,-.003,.0008),(.001,-.004,.0009),(.007,-.002,.0008)]
    scl,sm=authored_disk("SyntheticSclera",outer,inner,(.0004,.0003,.0012))
    iouter=[(.006,0,.0022),(.004,.0037,.0023),(0,.0052,.0022),(-.004,.0034,.0022),(-.0065,0,.0021),(-.004,-.0034,.0022),(0,-.0049,.0023),(.004,-.003,.0022)]
    iinner=[(.003,0,.0026),(.002,.0018,.0027),(0,.0026,.0028),(-.002,.0017,.0027),(-.0031,0,.0028),(-.002,-.0017,.0028),(0,-.0024,.0027),(.002,-.0014,.0026)]
    iris,im=authored_disk("SyntheticIris",iouter,iinner,(0.,0.,.0029))
    frame=bpy.data.objects.new("SyntheticExplicitFrame",None);sc.collection.objects.link(frame)
    sc.fate_eye_patch_sclera=scl;sc.fate_eye_patch_iris=iris;sc.fate_eye_patch_frame=frame;sc.fate_eye_patch_min_depth=.0005;sc.fate_eye_patch_max_depth=.004
    sm.surface_render_method="DITHERED"
    # Actual packed 4x4 source image, nonconstant RGBA blend.
    bs=next(n for n in im.node_tree.nodes if n.type=="BSDF_PRINCIPLED")
    tex=im.node_tree.nodes.new("ShaderNodeTexImage");img=bpy.data.images.new("SyntheticOriginalRGBA",width=4,height=4,alpha=True)
    values=np.array([(0.5,.3,.6,[0.,.25,.5,1.][j%4])for j in range(16)],dtype=np.float32).reshape(-1)
    img.pixels.foreach_set(values);img.update();img.pack();tex.image=img
    im.node_tree.links.new(tex.outputs["Color"],bs.inputs["Base Color"]);im.node_tree.links.new(tex.outputs["Alpha"],bs.inputs["Alpha"]);im.surface_render_method="BLENDED"
    # Actual Blender metadata operators, not manual fake role assignment.
    for o,role,mode in ((scl,"Sclera","OPAQUE"),(iris,"Iris","BLEND")):
        select(o);sc.fate_eye_patch_role=role;sc.fate_eye_patch_alpha=mode;check(bpy.ops.fate_eye_patch.tag_material()=={"FINISHED"})
    # Actual row-mark operator on existing first rim (no geometry generation).
    select(scl);sc.fate_eye_patch_row=0
    bpy.ops.object.mode_set(mode="EDIT");bpy.context.tool_settings.mesh_select_mode=(False,True,False)
    import bmesh
    bm=bmesh.from_edit_mesh(scl.data);bm.verts.index_update();bm.edges.index_update()
    for f in bm.faces:f.select_set(False)
    for e in bm.edges:e.select_set(False)
    for v in bm.verts:v.select_set(False)
    for e in bm.edges:
        if all(v.index<8 for v in e.verts):e.select_set(True)
    bmesh.update_edit_mesh(scl.data,loop_triangles=False,destructive=False)
    check(bpy.ops.fate_eye_patch.mark_row()=={"FINISHED"});bpy.ops.object.mode_set(mode="OBJECT")
    bpy.context.view_layer.update();check(bpy.ops.fate_eye_patch.review()=={"FINISHED"})
    return sc,scl,iris,frame,sm,im,bs,tex

if mode=="create":
    root.mkdir(exist_ok=False);sc,scl,iris,frame,sm,im,bs,tex=setup()
    review=lambda:ep.scene_review(sc)
    proof=review();rows=[]
    check(proof["sclera"]["rim_vertices"]==8 and proof["iris"]["rim_vertices"]==8 and proof["minimum_actual_layer_depth_m"]>=.0005)
    # Verify source metadata layer roles, texture links and geometry are real.
    m=iris.data;attr=m.attributes[ep.ROW+"001"];old=[x.value for x in attr.data];rim=m.attributes[ep.ROW+"000"]
    for x,y in zip(attr.data,rim.data):x.value=y.value
    rejects("duplicate actual row",review,"Rows must have distinct",rows)
    for x,v in zip(attr.data,old):x.value=v
    marked=next(x for x in attr.data if x.value);marked.value=0;rejects("broken row cycle",review,"simple closed edge cycle",rows);marked.value=1
    co=iris.data.vertices[1].co.copy();iris.data.vertices[1].co=iris.data.vertices[0].co;iris.data.update()
    rejects("degenerate projected triangle",review,"folded/degenerate",rows);iris.data.vertices[1].co=co;iris.data.update()
    q=iris.location.copy();iris.location.z-=.002;bpy.context.view_layer.update();rejects("iris crosses sclera",review,"depth margin violated",rows);iris.location=q;bpy.context.view_layer.update()
    iris.location.z+=.010;bpy.context.view_layer.update();rejects("floating iris",review,"depth margin violated",rows);iris.location=q;bpy.context.view_layer.update()
    iris.location.x+=.025;bpy.context.view_layer.update();rejects("unsupported iris footprint",review,"not fully supported",rows);iris.location=q;bpy.context.view_layer.update()
    layer=iris.data.uv_layers.active;uvold=[x.uv.copy()for x in layer.data]
    for x in layer.data:x.uv.x=1.-x.uv.x
    rejects("flipped UV0",review,"UV0 triangle invalid",rows)
    for x,v in zip(layer.data,uvold):x.uv=v
    a,b=iris.data.polygons[0],iris.data.polygons[2]
    for dst,src in zip(a.loop_indices,b.loop_indices):layer.data[dst].uv=uvold[src]
    rejects("UV0 independent interior overlap",review,"Actual UV0 triangles overlap",rows)
    for x,v in zip(layer.data,uvold):x.uv=v
    alpha=bs.inputs["Alpha"];im.node_tree.links.remove(alpha.links[0]);rejects("fake blend missing alpha link",review,"BLEND Iris needs",rows);im.node_tree.links.new(tex.outputs["Alpha"],alpha)
    im[ep.ALPHA]="OPAQUE";rejects("opaque claim with alpha blend",review,"Opaque layer must",rows);im[ep.ALPHA]="BLEND"
    # Separate actual opaque iris variant positive; no fake alpha alias.
    im.node_tree.links.remove(alpha.links[0]);im.surface_render_method="DITHERED";alpha.default_value=1.;im[ep.ALPHA]="OPAQUE";opaque=review();check(opaque["iris"]["material"]["alpha_mode"]=="OPAQUE")
    im[ep.ALPHA]="BLEND";im.surface_render_method="BLENDED";im.node_tree.links.new(tex.outputs["Alpha"],alpha)
    uvnode=im.node_tree.nodes.new("ShaderNodeUVMap");uvnode.uv_map="IncorrectUV";im.node_tree.links.new(uvnode.outputs["UV"],tex.inputs["Vector"])
    rejects("wrong actual texture UV chart",review,"exact declared active UV0",rows);im.node_tree.nodes.remove(uvnode)
    # Material ownership rejects sharing with an unrelated third mesh.
    extra=iris.copy();extra.data=iris.data.copy();sc.collection.objects.link(extra)
    rejects("shared eye material",review,"Layer material shared",rows);bpy.data.objects.remove(extra,do_unlink=True)
    prior=frame.scale.copy();frame.scale.x=-1;bpy.context.view_layer.update();rejects("reflected eye frame",review,"no reflection",rows);frame.scale=prior;bpy.context.view_layer.update()
    check(review()==proof,"Exact source restoration failed")
    # New valid explicit artist change makes a new digest, not an inferred
    # revision or a silently stale prior receipt.
    iris.location.z+=.0001;bpy.context.view_layer.update();changed=review();check(changed["iris"]["source_sha256"]!=proof["iris"]["source_sha256"]);iris.location=q;bpy.context.view_layer.update();check(review()==proof)
    out=root/"actual-pair-review.json";check(bpy.ops.fate_eye_patch.export_review('EXEC_DEFAULT',filepath=str(out.resolve()))=={"FINISHED"});check(json.loads(out.read_text())==proof)
    ep.unregister();check(hasattr(bpy.types.Scene,"fate_retopo_role"));ep.register()
    # Reassign opt-in Scene UI pointer properties after registration test.
    sc.fate_eye_patch_sclera=scl;sc.fate_eye_patch_iris=iris;sc.fate_eye_patch_frame=frame;sc.fate_eye_patch_min_depth=.0005;sc.fate_eye_patch_max_depth=.004;check(review()==proof)
    bpy.context.preferences.filepaths.save_version=0
    blend=root/"Fate-ArtistEyePatch-synthetic.blend";bpy.ops.wm.save_as_mainfile(filepath=str(blend.resolve()),compress=True)
    receipt={"kind":"actual_blender_eye_patch_synthetic_create","blend_sha256":sha(blend),"retopo_module_sha256":sha(canonical/"fate_face_retopology_workbench.py"),"actual_pair_review_sha256":sha(out),"review":proof,"opaque_iris_positive":opaque["iris"]["material"],"negative_cases":rows,"actual_mark_tag_review_export_operators":True,"source_art_accepted":False,"native_signed":False}
    (root/"create-receipt.json").write_text(json.dumps(receipt,indent=2,sort_keys=True)+"\n")
    print("Actual synthetic eye patch",len(rows),"negatives",sha(blend))
elif mode=="cold":
    blend=root/"Fate-ArtistEyePatch-synthetic.blend";before=sha(blend);receipt=json.loads((root/"create-receipt.json").read_text());check(before==receipt["blend_sha256"])
    bpy.ops.wm.open_mainfile(filepath=str(blend.resolve()),use_scripts=False);check(ep.scene_review(bpy.context.scene)==receipt["review"]);check(bpy.ops.fate_eye_patch.review()=={"FINISHED"});check(sha(blend)==before)
    (root/"cold-receipt.json").write_text(json.dumps({"kind":"actual_blender_eye_patch_synthetic_cold_reopen","blend_sha256":before,"create_receipt_sha256":sha(root/"create-receipt.json"),"exact_review_replayed":True,"source_unchanged":True,"art_accepted":False,"native_signed":False},indent=2,sort_keys=True)+"\n")
    print("Actual eye patch cold success",before)
else:raise ValueError(mode)
