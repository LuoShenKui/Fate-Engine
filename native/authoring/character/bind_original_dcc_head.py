"""Blender-only rigid head art intake, using an existing original Fate rig.

Imports explicitly listed source mesh-local geometry; never generates a face,
retopologizes art, silently applies modifiers, or changes the armature. A
positive uniform bind transform maps the mesh into Fate_Head rest space.
MaterialRole deliberately selects the existing canonical native template
slot. This first bridge is geometry/shape-key/role transfer, not pigment
transfer, full-body retargeting, art acceptance, or signed runtime approval.
"""
import hashlib
import json
import math
import shutil
import sys
import tempfile
from pathlib import Path

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0,str(Path(__file__).resolve().parent))
from preflight_original_dcc_glb import report
from bind_original_dcc_expressions import bind
from prove_original_dcc_uv0 import source_uv_snapshot, baked_triangles, prove

ROLE_MATERIALS={
    "HeadSkin":"Fate_Head_Skin",
    "EyeSurface":"Fate_Eye_Surface",
    "EyeInk":"Fate_Eyelid_Ink",
    "Brow":"Fate_Brow",
    "MouthInk":"Fate_Mouth_Ink",
    "HairBase":"Fate_Hair_Base",
    "HairDetail":"Fate_Hair_Detail",
}
RIG_NAME="Fate_HeadRig_v01"
HEAD="Fate_Head"


def expect(ok,msg):
    if not ok:
        raise ValueError(msg)


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def matrix_values(m):
    return [[float(x) for x in row] for row in m]


def transform(value):
    expect(isinstance(value,list) and len(value)==4 and
           all(isinstance(r,list) and len(r)==4 and all(type(v) in (int,float) and math.isfinite(v) for v in r) for r in value),
           "source_to_head_rest must be a finite row-major 4x4 matrix")
    expect(value[3]==[0,0,0,1],"Bind transform requires affine last row")
    m=Matrix(value)
    a=m.to_3x3()
    axes=[a.col[i] for i in range(3)]
    scale=axes[0].length
    expect(0.001<=scale<=100. and a.determinant()>0.,"Bind requires positive uniform scale and no reflection")
    expect(all(abs(v.length-scale)<=1e-5*scale for v in axes) and
           all(abs(axes[i].dot(axes[j]))<=1e-5*scale*scale for i in range(3) for j in range(i+1,3)),
           "Bind transform cannot shear or nonuniformly scale authored art")
    expect(Vector(m.translation).length<=1.,"Head-rest offset exceeds one metre")
    return m


def bare_mesh(obj):
    expect(obj.type=="MESH",f"{obj.name}: explicit source must be mesh")
    expect(obj.parent is None and not obj.modifiers and not obj.constraints and not obj.vertex_groups,
           f"{obj.name}: source must be independent unrigged geometry without modifiers or constraints")
    expect(not obj.animation_data and not obj.data.animation_data,
           f"{obj.name}: animated source object/data unsupported")
    expect(all(math.isfinite(c) for v in obj.data.vertices for c in v.co),f"{obj.name}: nonfinite vertex")
    expect(3<=len(obj.data.vertices)<=65536 and obj.data.polygons,
           f"{obj.name}: invalid geometry budget")
    expect(len(obj.data.materials)==1 and obj.data.materials[0] is not None and
           all(p.material_index==0 for p in obj.data.polygons),
           f"{obj.name}: one authored material role per mesh required; split explicitly")
    keys=obj.data.shape_keys
    if keys:
        expect(keys.use_relative and not keys.animation_data,f"{obj.name}: relative unanimated keys required")
        basis=keys.key_blocks[0]
        expect(len(keys.key_blocks)<=257 and all(k.relative_key==basis and k.value==0. for k in keys.key_blocks),
               f"{obj.name}: only neutral independent Basis-relative keys admitted")
        expect(all(len(k.data)==len(obj.data.vertices) and all(math.isfinite(c) for v in k.data for c in v.co)
                   for k in keys.key_blocks),f"{obj.name}: invalid shape key positions")
    return [k.name for k in keys.key_blocks] if keys else []


def rigid_head(obj,rig):
    mods=[m for m in obj.modifiers if m.type=="ARMATURE"]
    group=obj.vertex_groups.get(HEAD)
    return (obj.type=="MESH" and obj.parent==rig and not obj.children and len(mods)==1 and mods[0].object==rig
        and group is not None and all(any(g.group==group.index and abs(g.weight-1.)<1e-6 for g in v.groups)
        and not any(g.group!=group.index and g.weight>0. and obj.vertex_groups[g.group].name in rig.data.bones
                    for g in v.groups) for v in obj.data.vertices))


def rig_snapshot(rig):
    return {"object_matrix":matrix_values(rig.matrix_world),
            "bones":[{"name":b.name,"parent":b.parent.name if b.parent else None,
                      "local":matrix_values(b.matrix_local)} for b in rig.data.bones]}


def positions(obj):
    return [tuple(v.co) for v in obj.data.vertices]


def keys_snapshot(obj):
    return {k.name:[tuple(v.co) for v in k.data] for k in obj.data.shape_keys.key_blocks} if obj.data.shape_keys else {}


def check_pose(obj,rig,transform_matrix,base,expected_keys):
    # Exact actual neutral and head-rotated Blender depsgraph geometry.
    head=rig.pose.bones[HEAD]
    old=head.matrix_basis.copy()
    target=[transform_matrix@Vector(v) for v in base]
    result={}
    try:
        for label,pose in [("neutral",Matrix.Identity(4)),("head_rotated",Matrix.Rotation(.4,4,"Z"))]:
            head.matrix_basis=pose
            bpy.context.view_layer.update()
            dg=bpy.context.evaluated_depsgraph_get()
            ev=obj.evaluated_get(dg)
            m=ev.to_mesh()
            try:
                expect(len(m.vertices)==len(base),"Rig changed vertex topology")
                skin=head.matrix@rig.data.bones[HEAD].matrix_local.inverted()
                expected=[rig.matrix_world @ skin @ v for v in target]
                err=max((ev.matrix_world @ v.co - e).length for v,e in zip(m.vertices,expected))
                expect(err<=2e-6,f"{label}: head bind pose does not match explicit transform ({err})")
                result[label+"_max_error_m"]=err
            finally:
                ev.to_mesh_clear()
        # Pose is restored before exercising each authored relative shape.
        head.matrix_basis=old
        bpy.context.view_layer.update()
        for name,coords in expected_keys.items():
            if name==obj.data.shape_keys.key_blocks[0].name:continue
            key=obj.data.shape_keys.key_blocks[name];key.value=1.
            bpy.context.view_layer.update()
            ev=obj.evaluated_get(bpy.context.evaluated_depsgraph_get());m=ev.to_mesh()
            try:
                err=max((ev.matrix_world @ v.co - rig.matrix_world @ (transform_matrix@Vector(e))).length
                        for v,e in zip(m.vertices,coords))
                expect(err<=2e-6,f"{name}: shape evaluation changed authored position ({err})")
                result["shape_"+name+"_max_error_m"]=err
            finally:
                ev.to_mesh_clear();key.value=0.
        bpy.context.view_layer.update()
    finally:
        head.matrix_basis=old
        if obj.data.shape_keys:
            for k in obj.data.shape_keys.key_blocks:k.value=0.
        bpy.context.view_layer.update()
    return result


def bridge(template,source,mapping,output):
    expect(template.is_file() and source.is_file() and template!=source,"Separate original rig template and independent art .blend required")
    expect(not output.exists() and output.parent.is_dir(),"Choose new output directory with existing parent")
    recipe=json.loads(mapping.read_text())
    expect(isinstance(recipe,dict) and set(recipe)<= {"version","meshes","expressions"}
           and set(recipe)>={"version","meshes"} and type(recipe["version"]) is int and recipe["version"]==1,
           "Version 1 explicit bind mapping required")
    entries=recipe["meshes"]
    expect(isinstance(entries,list) and 0<len(entries)<=32,"One to 32 explicit mesh bindings required")
    source_names=set();dest_names=set()
    for e in entries:
        expect(isinstance(e,dict) and set(e)=={"source_object","export_node","replace_existing","material_role","source_to_head_rest"},
               "Each binding requires named source/export, replacement choice, MaterialRole and matrix")
        a,b=e["source_object"],e["export_node"]
        expect(isinstance(a,str) and a and isinstance(b,str) and b.startswith("Fate_") and 0<len(b)<=128
               and a not in source_names and b not in dest_names,"Duplicate/invalid source or stable Fate export name")
        expect(type(e["replace_existing"]) is bool and e["material_role"] in ROLE_MATERIALS,"Explicit valid MaterialRole/replacement choice required")
        expect(b not in (RIG_NAME,HEAD,"Fate_BaseBody_v01","Fate_Original_Pleated_Skirt","Fate_Original_Tailored_Vest"),
               "Rigid head bridge cannot replace physical body/rig roles")
        transform(e["source_to_head_rest"])
        source_names.add(a);dest_names.add(b)
    receipt={"schema":1,"template_sha256":digest(template),"source_sha256":digest(source),"mapping_sha256":digest(mapping),
             "art_accepted":False,"native_loader_verified":False,"native_cook_verified":False,
             "meshes":[]}
    bpy.ops.wm.open_mainfile(filepath=str(template))
    rig=bpy.data.objects.get(RIG_NAME)
    expect(rig and rig.type=="ARMATURE" and HEAD in rig.data.bones and rig.data.pose_position=="POSE",
           "Existing canonical original Fate rig and head required")
    expect(all(b.matrix_basis==Matrix.Identity(4) for b in rig.pose.bones),"Template rig must be in neutral rest pose")
    rig_before=rig_snapshot(rig)
    # Resolve template targets/materials before appending source objects; no
    # name collisions can cause a different object to be substituted.
    slots={}
    for e in entries:
        dest=bpy.data.objects.get(e["export_node"])
        expect(bool(dest)==e["replace_existing"],f"{e['export_node']}: replacement decision does not match template")
        if dest:expect(rigid_head(dest,rig),f"{dest.name}: existing target not a replaceable rigid-head mesh")
        mat=bpy.data.materials.get(ROLE_MATERIALS[e["material_role"]])
        expect(mat is not None,f"Missing canonical template MaterialRole {e['material_role']}")
        if dest:expect(len(dest.data.materials)==1 and dest.data.materials[0]==mat,
                       f"{dest.name}: replacement MaterialRole must match")
        slots[e["export_node"]]=(dest,mat)
    existing_images={i.as_pointer() for i in bpy.data.images}
    with bpy.data.libraries.load(str(source),link=False) as (src,dst):
        expect(source_names<=set(src.objects),"Explicit art source object missing")
        ordered=[e["source_object"] for e in entries]
        dst.objects=ordered
    # This stage explicitly transfers the template MaterialRole, not source
    # paint. Do not accidentally attach private reference/pigment pixels
    # as unused material dependencies of an appended object.
    expect(all(i.as_pointer() in existing_images for i in bpy.data.images),
           "Source image dependencies are unsupported by the role-only head bridge")
    uv_snapshots=[]
    for e,obj in zip(entries,dst.objects):
        expect(obj is not None,"Append of explicit art source failed")
        shape_names=bare_mesh(obj)
        base=positions(obj);authored_keys=keys_snapshot(obj)
        uv_source=source_uv_snapshot(obj)
        original_material=obj.data.materials[0].name
        dest,mat=slots[e["export_node"]]
        old_count=len(dest.data.vertices) if dest else None
        if dest:bpy.data.objects.remove(dest,do_unlink=True)
        # Fresh source mesh remains independently authored and its data are
        # moved into a copy of the rig template, never modifying source .blend.
        # A mapping intentionally ignores any source object/world transform:
        # the supplied affine matrix is from mesh coordinates, not scene pose.
        source_to_bone=transform(e["source_to_head_rest"])
        expect(all((source_to_bone@Vector(v)).length<=.65
                   for coords in [base,*authored_keys.values()] for v in coords),
               f"{obj.name}: mapped positions exceed rigid head envelope")
        bake=rig.data.bones[HEAD].matrix_local@source_to_bone
        obj.data=obj.data.copy()
        obj.data.transform(bake,shape_keys=True);obj.data.update()
        obj.data.calc_loop_triangles()
        expect(obj.data.loop_triangles and all(t.area>1e-12 for t in obj.data.loop_triangles),
               f"{obj.name}: zero-area geometry in bound head mesh")
        uv_snapshots.append((uv_source,baked_triangles(obj,uv_source)))
        obj.data.materials.clear();obj.data.materials.append(mat)
        obj.name=e["export_node"];expect(obj.name==e["export_node"],"Stable export node collision")
        obj.data.name=obj.name+"_IndependentMesh"
        obj.parent=rig;obj.matrix_parent_inverse=Matrix.Identity(4);obj.matrix_basis=Matrix.Identity(4)
        bpy.context.scene.collection.objects.link(obj)
        group=obj.vertex_groups.new(name=HEAD);group.add(list(range(len(base))),1.,"REPLACE")
        mod=obj.modifiers.new("Fate explicit rigid-head skin","ARMATURE");mod.object=rig
        obj["Fate_MaterialRole"]=e["material_role"]
        bpy.context.view_layer.update()
        expect(rigid_head(obj,rig),"Explicit rigid binding postcondition failed")
        expect(len(obj.data.vertices)==len(base),"Authored mesh topology changed")
        errors=check_pose(obj,rig,bake,base,authored_keys)
        # A shape key moved with the same exact transform as its base mesh.
        if authored_keys:
            expect(list(keys_snapshot(obj))==shape_names,"Shape key name/order changed")
        receipt["meshes"].append({"source_object":e["source_object"],"export_node":obj.name,
            "source_vertices":len(base),"replaced_vertices":old_count,"shape_keys":shape_names,
            "source_material":original_material,"material_role":e["material_role"],"canonical_material":mat.name,
            "source_to_head_rest":e["source_to_head_rest"],"source_to_rig":matrix_values(bake),"pose_checks":errors})
    expect(rig_snapshot(rig)==rig_before,"Original rig rest transforms changed")
    receipt["rig_rest_preserved"]=True;receipt["rig_bone_count"]=len(rig_before["bones"])
    # Require every exported geometry node to remain on the original rig.
    bpy.ops.object.select_all(action="DESELECT")
    for o in bpy.context.scene.objects:
        if o==rig:o.select_set(True)
        elif o.type=="MESH":
            expect(o.parent==rig and any(m.type=="ARMATURE" and m.object==rig for m in o.modifiers),
                   f"Unexpected nonrigged template mesh: {o.name}")
            o.select_set(True)
    bpy.context.view_layer.objects.active=rig
    temp=Path(tempfile.mkdtemp(prefix=".fate-head-pending-",dir=output.parent))
    try:
        bpy.ops.wm.save_as_mainfile(filepath=str(temp/"character.blend"),compress=True)
        bpy.ops.export_scene.gltf(filepath=str(temp/"character.glb"),use_selection=True,
            export_format="GLB",export_skins=True,export_morph=True,export_morph_normal=False,
            export_animations=False,export_apply=False)
        raw=(temp/"character.glb").read_bytes()
        if "expressions" in recipe:
            raw,preflight=bind(raw,{"version":1,"expressions":recipe["expressions"]})
            (temp/"character.glb").write_bytes(raw)
        else:
            preflight=report(raw)
            expect(preflight["checks_pass"],json.dumps(preflight["issues"]))
        expect(digest(template)==receipt["template_sha256"] and digest(source)==receipt["source_sha256"],
               "Original authoring inputs changed")
        receipt["glb_sha256"]=hashlib.sha256(raw).hexdigest()
        receipt["blend_sha256"]=digest(temp/"character.blend")
        receipt["preflight"]=preflight
        receipt["uv0_correspondence"]=prove(raw,receipt["meshes"],uv_snapshots)
        (temp/"receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
        expect(not output.exists(),"Output appeared during bridging")
        temp.rename(output)
        print(json.dumps(receipt,indent=2))
    finally:
        if temp.exists():shutil.rmtree(temp)


if __name__=="__main__":
    template,source,mapping,output=[Path(a).resolve() for a in sys.argv[sys.argv.index("--")+1:]]
    bridge(template,source,mapping,output)
