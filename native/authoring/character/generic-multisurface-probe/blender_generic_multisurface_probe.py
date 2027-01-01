"""Original abstract DCC -> measured raw witness -> ordinary Blender GLB export.

No human data, original Fate model, custom exporter, signing or admission.
Run only fresh isolated factory Blender. Strict raw gate is never weakened;
if Blender's stock export is outside the profile, preserve its actual failure.
"""
import hashlib
import json
import math
import os
import struct
import sys
from pathlib import Path
import bpy
from mathutils import Matrix, Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
from verify_generic_multisurface_glb import SCHEMA, source, strict, verify

RIG="AbstractDeformRig"
BONES=("structural:root","joint:trunk","joint:branch","joint:left","joint:right")
SURFACES=("surface:body","surface:left","surface:right")
MATS=("Abstract.Body","Abstract.Left","Abstract.Right")
MARKER="fate_abstract_multisurface_probe_v1"
FLAGS={MARKER:True,"fate_workspace_stageable":False,"fate_art_accepted":False,"fate_native_accepted":False}
SPEC=((BONES[0],None,(0,0,0),(0,0,1)),
      (BONES[1],BONES[0],(0,0,1),(0,0,2)),
      (BONES[2],BONES[1],(0,0,2),(0,0,3)),
      (BONES[3],BONES[1],(-1,0,2),(-1,0,3)),
      (BONES[4],BONES[1],(1,0,2),(1,0,3)))
UVS=((0,0),(1,0),(0,1))
MESH_ATTRS={"position",".edge_verts",".corner_vert",".corner_edge","material_index","sharp_face","sharp_edge",
            ".select_vert",".select_edge",".select_poly","UVMap"}
I=Matrix.Identity(4)
C=Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))

def need(ok,msg):
    if not ok:raise ValueError(msg)
def json_bytes(d):return (json.dumps(d,sort_keys=True,separators=(",",":"),allow_nan=False)+"\n").encode()
def sha(raw):return hashlib.sha256(raw).hexdigest()
def file_sha(p):
    with p.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
def pin(path,h):
    p=Path(path)
    need(p.is_absolute() and p.resolve(strict=True)==p and p.is_file() and not p.is_symlink() and p.stat().st_nlink==1 and 0<p.stat().st_size<=64*1024*1024 and file_sha(p)==h,"Exact trusted local input required")
    return p
def fresh(path):
    p=Path(path)
    need(p.is_absolute() and p.parent.resolve(strict=True)==p.parent and p.parent.is_dir() and not p.exists() and not p.is_symlink(),"Fresh private output directory required")
    p.mkdir(mode=0o700);return p
def write(p,raw):
    with os.fdopen(os.open(p,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600),"wb") as f:f.write(raw)
def f32(v):return struct.unpack("<f",struct.pack("<f",v))[0]
def xyz(v):return [f32(v[0]),f32(v[2]),f32(-v[1])]
def rows(m):return [float(m[r][c]) for c in range(4) for r in range(4)]
def same(a,b,e=1e-7):return all(abs(float(a[r][c])-float(b[r][c]))<=e for r in range(4) for c in range(4))
def actual_open(p):
    with bpy.data.libraries.load(str(p),link=False) as (src,dst):
        need(set(src.images)<={"Render Result"},"Unexpected image datablock")
    need(bpy.ops.wm.open_mainfile(filepath=str(p),use_scripts=False)=={"FINISHED"},"Actual Blender source open failed")
    need(Path(bpy.data.filepath).resolve()==p and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.data.use_autopack,"Exact trusted no-autoexec source")
    for im in bpy.data.images:
        need(im.name=="Render Result" and im.type=="RENDER_RESULT" and im.source=="VIEWER" and not im.filepath and not im.packed_file and not im.packed_files and not im.has_data and tuple(im.size)==(0,0),"No image data allowed")
    bpy.context.view_layer.update()
def own_props(owner,expected=()):
    need(set(owner.keys())==set(expected),"Unexpected custom ID property")
def empty_images():
    for im in bpy.data.images:
        need(im.name=="Render Result" and im.type=="RENDER_RESULT" and im.source=="VIEWER" and not im.filepath and not im.packed_file and not im.packed_files and not im.has_data and tuple(im.size)==(0,0),"No image data allowed")
        own_props(im)
def factory_empty_images():
    # Exact observed Blender4.3.2 startup roles. Viewer is only permitted
    # during fresh factory verification, never in captured source/stage.
    need({im.name:im.users for im in bpy.data.images}=={"Render Result":1,"Viewer Node":0},
         "Unexpected factory image inventory")
    for im in bpy.data.images:
        expected_type="RENDER_RESULT" if im.name=="Render Result" else "COMPOSITING"
        # Actual Blender4.3.2 factory Viewer has nominal 256x256 dimensions
        # but has_data=false, no packed bytes or path. Only this exact builtin
        # pristine slot is allowed here; captured source still permits only
        # empty 0x0 Render Result, never Viewer.
        expected_size=(0,0) if im.name=="Render Result" else (256,256)
        need(im.type==expected_type and im.source=="VIEWER" and not im.filepath and not im.filepath_raw and not im.packed_file and
             not im.packed_files and not im.has_data and tuple(im.size)==expected_size,"Unexpected factory image payload")
        own_props(im);need(im.library is None and not getattr(im,"animation_data",None),"Unexpected linked/animated factory image")
def no_content_except(allowed):
    # Blender factory UI datablocks remain non-exporting shell data. All
    # other ID collection types must be empty unless explicitly allowed.
    ui={"screens","workspaces","window_managers"}
    for prop in bpy.data.bl_rna.properties:
        if prop.type!="COLLECTION":continue
        key=prop.identifier;seq=getattr(bpy.data,key)
        if key not in allowed and key not in ui:need(len(seq)==0,"Unexpected global source datablock: "+key)
        if key in ui:
            for q in seq:
                if hasattr(q,"keys"):own_props(q)
                need(q.library is None and not getattr(q,"animation_data",None),"Unexpected linked/animated UI shell datablock")
def designed_vertices(i):
    x=(0,-1,1)[i];return ((x,0,2),(x+.25,0,2),(x,0,2.25))
def factory_guard():
    scene=bpy.context.scene
    need(not bpy.data.filepath and not bpy.data.use_autopack and not bpy.context.preferences.filepaths.use_scripts_auto_execute and len(bpy.data.scenes)==1 and
         set(bpy.data.objects)==set(scene.objects) and {o.name:o.type for o in bpy.data.objects}=={"Cube":"MESH","Camera":"CAMERA","Light":"LIGHT"},
         "Exact pristine factory object inventory required before deletion")
    # Exact names and users from actual read-only Blender4.3.2 factory
    # diagnostic; no generic allowance for caller-selected data.
    inventory=((bpy.data.meshes,{"Cube":1}),(bpy.data.cameras,{"Camera":1}),
        (bpy.data.lights,{"Light":1}),(bpy.data.collections,{"Collection":1}),
        (bpy.data.worlds,{"World":1}),(bpy.data.materials,{"Material":1,"Dots Stroke":0}),
        (bpy.data.linestyles,{"LineStyle":1}),(bpy.data.palettes,{"Palette":3}))
    need(all({q.name:q.users for q in seq}==expected for seq,expected in inventory) and
         {o.name:(o.users,o.data.name,tuple(c.name for c in o.users_collection)) for o in bpy.data.objects}==
         {"Cube":(1,"Cube",("Collection",)),"Camera":(1,"Camera",("Collection",)),"Light":(1,"Light",("Collection",))} and
         scene.name=="Scene" and scene.users==1 and scene.world==bpy.data.worlds["World"] and scene.camera==bpy.data.objects["Camera"] and
         not bpy.data.libraries and not bpy.data.texts,"Unexpected factory datablock inventory/ownership")
    no_content_except({"scenes","objects","meshes","cameras","lights","collections","worlds","materials","images","linestyles","palettes"})
    factory_empty_images()
    for q in [scene,*bpy.data.objects,*(q for seq,_ in inventory for q in seq)]:
        own_props(q);need(q.library is None and not getattr(q,"animation_data",None),"Unexpected linked or animated factory datablock")
    return scene
def create(out_arg):
    # Pristine factory startup enforced by main; do not touch an existing file.
    scene=factory_guard()
    for o in list(bpy.data.objects):bpy.data.objects.remove(o,do_unlink=True)
    for seq in (bpy.data.meshes,bpy.data.cameras,bpy.data.lights,bpy.data.materials):
        for d in list(seq):
            need(d.users==0,"Unexpected factory data owner");seq.remove(d)
    scene.world=None
    for world in list(bpy.data.worlds):
        need(world.users==0,"Unexpected factory world owner");bpy.data.worlds.remove(world)
    for collection in list(bpy.data.collections):bpy.data.collections.remove(collection,do_unlink=True)
    # Only exact just-verified factory shell defaults; no scene content or
    # externally loaded source was opened. Remove their known UI references.
    bpy.data.images.remove(bpy.data.images["Viewer Node"],do_unlink=True)
    bpy.data.linestyles.remove(bpy.data.linestyles["LineStyle"],do_unlink=True)
    bpy.data.palettes.remove(bpy.data.palettes["Palette"],do_unlink=True)
    need(not bpy.data.linestyles and not bpy.data.palettes,"Factory passive cleanup did not finish")
    empty_images()
    for k,v in FLAGS.items():scene[k]=v
    data=bpy.data.armatures.new(RIG);rig=bpy.data.objects.new(RIG,data);scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active=rig;rig.select_set(True)
    need(bpy.ops.object.mode_set(mode="EDIT")=={"FINISHED"},"Enter edit bones")
    # Deliberate abstract named geometry, not a human anatomy estimate.
    for name,parent,h,t in SPEC:
        b=data.edit_bones.new(name);need(b.name==name,"Exact source bone name")
        b.head=h;b.tail=t;b.use_deform=parent is not None;b.use_connect=False
        if parent is not None:b.parent=data.edit_bones[parent]
        b.bbone_segments=1;b.inherit_scale="FULL";b.align_roll(Vector((0,1,0)))
    need(bpy.ops.object.mode_set(mode="OBJECT")=={"FINISHED"},"Exit edit bones")
    for i,(name,material) in enumerate(zip(SURFACES,MATS)):
        # Distinct real source coordinates, deliberately exactly float32.
        verts=designed_vertices(i)
        mesh=bpy.data.meshes.new(name);mesh.from_pydata(verts,[],[(0,1,2)]);mesh.update()
        o=bpy.data.objects.new(name,mesh);scene.collection.objects.link(o)
        uv=mesh.uv_layers.new(name="UVMap")
        for l,q in zip(mesh.polygons[0].loop_indices,UVS):uv.data[l].uv=q
        mat=bpy.data.materials.new(material);mat.diffuse_color=(1,1,1,1);mat.metallic=0;mat.roughness=.5;mesh.materials.append(mat)
        # Independent roots/no parent geometry transforms. The standard
        # glTF exporter owns skin association through the ordinary modifier.
        names=(BONES[1],BONES[2]) if i==0 else (BONES[i+2],)
        groups=[o.vertex_groups.new(name=n) for n in names]
        for v in mesh.vertices:
            if i==0 and v.index==1:
                for g in groups:g.add([v.index],.5,"REPLACE")
            else:groups[0].add([v.index],1.,"REPLACE")
        mod=o.modifiers.new(name="Abstract ordinary LBS",type="ARMATURE")
        mod.object=rig;mod.use_vertex_groups=True;mod.use_bone_envelopes=False;mod.use_deform_preserve_volume=False
        mod.use_multi_modifier=False;mod.invert_vertex_group=False
    bpy.context.view_layer.update()
    # Validate actual source before any file publication.
    capture(scene,"0"*64)
    out=fresh(out_arg);target=out/"abstract-source.blend"
    bpy.context.preferences.filepaths.save_version=0
    need(bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)=={"FINISHED"},"Actual fresh source save failed")
    write(out/"source-receipt.json",json_bytes({"source_sha256":file_sha(target),"abstract":True,"blender_saved":True,"raw_verified":False,"native_verified":False,"art_accepted":False,"production_admitted":False}))
    print("ABSTRACT BLENDER SOURCE SAVED, no export/native acceptance",file_sha(target))

def capture(scene,source_sha):
    own_props(scene,FLAGS);own_props(scene.collection);need(all(scene.get(k) is v for k,v in FLAGS.items()) and
        not bpy.data.use_autopack and len(bpy.data.scenes)==1 and set(bpy.data.objects)==set(scene.objects) and
        set(o.name for o in scene.objects)=={RIG,*SURFACES} and not bpy.data.libraries and not bpy.data.texts and not bpy.data.actions and not bpy.data.node_groups and
        not bpy.data.curves and not bpy.data.cameras and not bpy.data.lights and not scene.animation_data and scene.world is None and scene.camera is None and not bpy.data.collections,"Exact nonstageable abstract source only")
    no_content_except({"scenes","objects","meshes","armatures","materials","images"});empty_images()
    need(scene.library is None and all(tuple(o.users_collection)==(scene.collection,) for o in scene.objects),"Local exact root collection only")
    rig=scene.objects[RIG]
    own_props(rig);own_props(rig.data)
    need(rig.library is None and rig.data.library is None,"Local rig data only")
    need(rig.type=="ARMATURE" and rig.mode=="OBJECT" and rig.data.users==1 and set(bpy.data.armatures)=={rig.data} and not rig.parent and not rig.constraints and
         not rig.animation_data and not rig.data.animation_data and not rig.modifiers and rig.data.pose_position=="POSE" and same(rig.matrix_world,I),"Exact unique neutral rig")
    need(set(b.name for b in rig.data.bones)==set(BONES),"Exact actual abstract bone inventory")
    nodes=[{"id":"rig","node":rig.name,"kind":"structural","parent":None,"world":rows(rig.matrix_world)}]
    deform=[];bone_ids={b.name:"b:"+b.name for b in rig.data.bones}
    expected_rest={name:(parent,h,t) for name,parent,h,t in SPEC}
    for b in rig.data.bones:
        q=rig.pose.bones[b.name];own_props(b);own_props(q)
        parent,h,t=expected_rest[b.name]
        need((b.head_local-Vector(h)).length<=1e-6 and (b.tail_local-Vector(t)).length<=1e-6 and (b.matrix_local.to_3x3().col[2]-Vector((0,1,0))).length<=1e-6,"Exact designed abstract rest geometry and roll")
        need(not q.constraints and same(q.matrix_basis,I) and b.bbone_segments==1 and b.inherit_scale=="FULL" and b.use_inherit_rotation and b.use_local_location and not b.use_relative_parent and (b.tail_local-b.head_local).length>1e-6,"Ordinary neutral rigid bone")
        need(b.use_deform==(b.name!=BONES[0]) and (b.parent.name if b.parent else None)==parent,"Actual nondeform structural root and exact abstract hierarchy")
        k=bone_ids[b.name]
        if b.use_deform:deform.append(k)
        parent=bone_ids[b.parent.name] if b.parent else "rig"
        # Same established DCC generic rest-bone conversion: C @ bone world.
        nodes.append({"id":k,"node":b.name,"kind":"deform" if b.use_deform else "structural","parent":parent,"world":rows(C@rig.matrix_world@b.matrix_local)})
    surfaces=[];meshes=set();materials=set()
    for i,name in enumerate(SURFACES):
        o=scene.objects[name];m=o.data;own_props(o);own_props(m)
        need(o.library is None and m.library is None,"Local source mesh only")
        need(o.type=="MESH" and m.users==1 and o.mode=="OBJECT" and not o.parent and same(o.matrix_world,I) and not o.constraints and not o.animation_data and not m.animation_data and not m.shape_keys and len(o.modifiers)==1,"Actual independent identity source mesh")
        mod=o.modifiers[0]
        # Ordinary built-in modifiers may not expose ID properties at all.
        try:own_props(mod)
        except TypeError:pass
        need(mod.type=="ARMATURE" and mod.object==rig and mod.use_vertex_groups and not mod.use_bone_envelopes and not mod.use_deform_preserve_volume and not mod.use_multi_modifier and not mod.vertex_group and not mod.invert_vertex_group and mod.show_viewport and mod.show_render,"Ordinary enabled LBS")
        need(len(m.vertices)==3 and len(m.polygons)==1 and len(m.materials)==1 and m.materials[0] and len(m.uv_layers)==1,"Exact abstract geometry/material/UV inventory")
        need(tuple(tuple(v.co) for v in m.vertices)==designed_vertices(i) and tuple(m.polygons[0].vertices)==(0,1,2) and
             not m.has_custom_normals and not m.color_attributes and set(a.name for a in m.attributes)<=MESH_ATTRS,"Exact designed abstract raw geometry/attributes")
        mat=m.materials[0];own_props(mat)
        need(mat.name==MATS[i] and not mat.use_nodes and mat.node_tree is None and not mat.animation_data and mat.library is None and
             tuple(mat.diffuse_color)==(1.,1.,1.,1.) and mat.metallic==0 and mat.roughness==.5,"Exact designed neutral material")
        uv=m.uv_layers[0];need(uv.name=="UVMap" and uv.active_render and tuple(tuple(uv.data[l].uv) for l in m.polygons[0].loop_indices)==UVS,"Exact designed active rendered UV0")
        need(m.polygons[0].material_index==0,"Exact material primitive owner")
        meshes.add(m);materials.add(mat)
        m.calc_loop_triangles();need(len(m.loop_triangles)==1,"Actual indexed source triangle")
        allowed={bone_ids[BONES[1]],bone_ids[BONES[2]]} if i==0 else {bone_ids[BONES[i+2]]}
        need({bone_ids[g.name] for g in o.vertex_groups if g.name in bone_ids}==allowed and len(o.vertex_groups)==len(allowed),"Exact named weight group inventory")
        vv=[None]*len(m.vertices);tri=[]
        for loop_index in m.loop_triangles[0].loops:
            loop=m.loops[loop_index];v=m.vertices[loop.vertex_index];tri.append(v.index)
            declared={}
            for g in v.groups:
                need(0<=g.group<len(o.vertex_groups) and math.isfinite(g.weight) and 0<=g.weight<=1,"Invalid actual group slot")
                if g.weight>0:
                    k=bone_ids[o.vertex_groups[g.group].name];need(k not in declared,"Duplicate actual positive joint");declared[k]=float(g.weight)
            expected_weights=({bone_ids[BONES[1]]:.5,bone_ids[BONES[2]]:.5} if v.index==1 else {bone_ids[BONES[1]]:1.}) if i==0 else {bone_ids[BONES[i+2]]:1.}
            need(declared==expected_weights,"Actual intended abstract mixed or rigid weight")
            normal=m.corner_normals[loop_index].vector
            q=uv.data[loop_index].uv
            vv[v.index]={"position":xyz(v.co),"normal":xyz(normal),"uv":[f32(q[0]),f32(1-q[1])],"weights":declared}
        need(all(v is not None for v in vv),"Every source vertex measured via actual corner")
        k="s:"+o.name;nodes.append({"id":k,"node":o.name,"kind":"surface","parent":None,"world":rows(o.matrix_world)})
        # Explicit export policy expected full shared deform palette, from
        # actual Blender deform bones, not the exported GLB. Actual group
        # membership remains per surface. If exporter differs, strict fail.
        surfaces.append({"id":k+":primitive","node":k,"palette":sorted(deform),"allowed":sorted(allowed),
            "exclusive":None if i==0 else next(iter(allowed)),"material":{"name":mat.name,"base_color":list(mat.diffuse_color)},
            "vertices":vv,"triangles":[tri]})
    need(set(bpy.data.meshes)==meshes and set(bpy.data.materials)==materials,"No hidden source mesh or material")
    witness={"schema":SCHEMA,"source_kind":"externally-measured","source_sha256":source_sha,"nodes":nodes,"surfaces":surfaces}
    source(witness) # validate measured source before export is ever attempted
    return witness

def stage(source_arg,source_sha,out_arg):
    p=pin(source_arg,source_sha);actual_open(p);scene=bpy.context.scene
    w=capture(scene,source_sha);wr=json_bytes(w)
    out=fresh(out_arg);write(out/"source-witness.json",wr)
    for o in bpy.context.selected_objects:o.select_set(False)
    for name in (RIG,*SURFACES):scene.objects[name].select_set(True)
    bpy.context.view_layer.objects.active=scene.objects[RIG]
    glb=out/"abstract-export.glb"
    # Standard exporter only. No fixes, postprocessing, data promotion or
    # fallback if this strict neutral raw review rejects its actual output.
    result=bpy.ops.export_scene.gltf(filepath=str(glb),export_format="GLB",use_selection=True,
        export_yup=True,export_apply=False,export_animations=False,export_def_bones=True,export_leaf_bone=False,
        export_armature_object_remove=False,export_rest_position_armature=True,export_skins=True,
        export_all_influences=False,export_influence_nb=4,export_morph=False,export_extras=False,
        export_cameras=False,export_lights=False)
    if result!={"FINISHED"}:
        write(out/"export-failure.json",json_bytes({"source_sha256":source_sha,"witness_sha256":sha(wr),"actual_export_finished":False,"strict_raw_pass":False,"native_verified":False}))
        raise ValueError("Actual standard GLB export failed")
    need(file_sha(p)==source_sha and capture(scene,source_sha)==w,"Source changed during standard export")
    need(glb.is_file() and 28<=glb.stat().st_size<=64*1024*1024,"Actual export byte budget")
    raw=glb.read_bytes()
    try:proof=verify(raw,wr,sha(raw),sha(wr))
    except (ValueError,KeyError,TypeError,IndexError) as exc:
        write(out/"strict-raw-failure.json",json_bytes({"source_sha256":source_sha,"glb_sha256":sha(raw),"witness_sha256":sha(wr),
            "strict_raw_pass":False,"error":str(exc),"native_verified":False,"production_admitted":False,"art_accepted":False}))
        raise
    receipt={"source_sha256":source_sha,"strict_raw_pass":True,"proof":proof,"abstract":True,"native_verified":False,"production_admitted":False,"art_accepted":False}
    write(out/"stage-receipt.json",json_bytes(receipt));print("ACTUAL ABSTRACT BLENDER RAW REVIEW PASS",sha(raw),sha(wr))

def cold(source_arg,source_sha,stage_arg,receipt_sha,out_arg):
    p=pin(source_arg,source_sha);folder=Path(stage_arg)
    need(folder.is_absolute() and folder.resolve(strict=True)==folder and folder.is_dir(),"Exact stage directory required")
    need({p.name for p in folder.iterdir()}=={"stage-receipt.json","source-witness.json","abstract-export.glb"},"Unexpected cold stage inventory")
    rpath=pin(folder/"stage-receipt.json",receipt_sha);receipt=strict(rpath.read_bytes(),1024*1024)
    need(type(receipt)is dict and set(receipt)=={"source_sha256","strict_raw_pass","proof","abstract","native_verified","production_admitted","art_accepted"} and
         receipt["source_sha256"]==source_sha and receipt["strict_raw_pass"] is True and receipt["abstract"] is True and
         all(receipt[k] is False for k in ("native_verified","production_admitted","art_accepted")),"Exact successful stage without admission required")
    need(type(receipt["proof"])is dict and all(receipt["proof"].get(k) is False for k in ("native_import_verified","blender_verified","signed","production_admitted","art_accepted")),"Exact raw-only proof flags")
    actual_open(p);w=capture(bpy.context.scene,source_sha);wr=json_bytes(w)
    witness=pin(folder/"source-witness.json",receipt["proof"]["witness_sha256"])
    need(witness.read_bytes()==wr,"Independent cold measured witness differs")
    glb=pin(folder/"abstract-export.glb",receipt["proof"]["glb_sha256"])
    need(28<=glb.stat().st_size<=64*1024*1024,"Cold GLB budget")
    proof=verify(glb.read_bytes(),wr,receipt["proof"]["glb_sha256"],receipt["proof"]["witness_sha256"])
    need(proof==receipt["proof"] and file_sha(p)==source_sha and file_sha(rpath)==receipt_sha and file_sha(witness)==proof["witness_sha256"] and file_sha(glb)==proof["glb_sha256"],"Independent cold exact review or source bytes changed")
    out=fresh(out_arg);write(out/"cold-receipt.json",json_bytes({"exact_cold_review":True,"stage_receipt_sha256":receipt_sha,"proof":proof,"abstract":True,"native_verified":False,"production_admitted":False,"art_accepted":False}))
    print("ACTUAL INDEPENDENT COLD ABSTRACT RAW REVIEW PASS")

if __name__=="__main__":
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and sys.argv.count("--")==1,"Fresh background CLI only")
    f=sys.argv[1:sys.argv.index("--")]
    need(f[:-1]==["--factory-startup","-b","--disable-autoexec","-t","1","--python-exit-code","2","--python"] and Path(f[-1]).resolve(strict=True)==Path(__file__).resolve(strict=True),"Exact isolated startup only")
    a=sys.argv[sys.argv.index("--")+1:];need(a and (a[0],len(a)) in (("create",2),("stage",4),("cold",6)),"create OUT | stage SOURCE SHA OUT | cold SOURCE SHA STAGE RECEIPT_SHA OUT")
    if a[0]=="create":create(a[1])
    elif a[0]=="stage":stage(*a[1:])
    else:cold(*a[1:])
