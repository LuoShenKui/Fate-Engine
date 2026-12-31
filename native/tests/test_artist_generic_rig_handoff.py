"""Actual fixture import, neutral editable source, selected export, negatives;
technical nonhuman fixture, no art/rig-motion/runtime acceptance."""
import bpy,sys,json,hashlib,copy,struct
from pathlib import Path
from mathutils import Matrix
s,canonical,mode,fixture,out=sys.argv[sys.argv.index("--")+1:]
sys.path[:0]=[s,canonical]
import fate_artist_generic_rig_handoff as H
out=Path(out);fixture=Path(fixture)
I=Matrix.Identity(4)
EXPECTED="4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a"
BONES=["Chassis","GraspA","GraspA_End","GraspB","GraspB_End","GraspC","GraspC_End","GraspD","GraspD_End","TailPivot","TailLink","TailEnd","WingA","WingA_Ray1","WingA_Ray2","WingB","WingB_Ray1","WingB_Ray2"]
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def require(x,msg):assert x,msg
def reject(fn,label,neg):
    try:fn()
    except (ValueError,RuntimeError,KeyError,IndexError,TypeError)as e:neg.append({"case":label,"reason":str(e)});return
    raise AssertionError("Actual negative unexpectedly accepted: "+label)
def glb_change(raw,change):
    # Mutate own technical export bytes only; preserve exact JSON/BIN layout.
    n=struct.unpack_from("<I",raw,12)[0];d=json.loads(raw[20:20+n]);bin=bytearray(raw[28+n:])
    change(d,bin)
    j=json.dumps(d,separators=(",",":"),allow_nan=False).encode();j+=b" "*((-len(j))%4)
    return struct.pack("<4sII",b"glTF",2,28+len(j)+len(bin))+struct.pack("<I4s",len(j),b"JSON")+j+struct.pack("<I4s",len(bin),b"BIN\0")+bin
def mutate_float(d,buf,a,offset,amount):
    ac=d["accessors"][a]
    row=ac["sparse"]["values"]if "sparse"in ac else ac
    v=d["bufferViews"][row["bufferView"]];at=v.get("byteOffset",0)+row.get("byteOffset",0)+offset
    x=struct.unpack_from("<f",buf,at)[0];struct.pack_into("<f",buf,at,x+amount)
def check_fixture_preparation(prep):
    require(prep["source_glb_sha256"]==EXPECTED and prep["original_input_unchanged"] is True,"Exact nonhuman fixture provenance")
    require(prep["actual_imported_armatures"]==1 and prep["actual_imported_skin_objects"]==1 and prep["actual_imported_custom_shape_references"]==0,"Actual neutral import preparation owner counts")
    require(prep["fixture_import_options"]["disable_bone_shape"] is True,"Explicit optional display-helper exclusion")
def create():
    require(sha(fixture)==EXPECTED,"Exact original nonhuman fixture required")
    out.mkdir(exist_ok=False);bpy.ops.wm.read_factory_settings(use_empty=True)
    require(bpy.ops.import_scene.gltf(filepath=str(fixture),bone_heuristic="BLENDER",disable_bone_shape=True)=={"FINISHED"},"Actual GLB import")
    rs=[o for o in bpy.context.scene.objects if o.type=="ARMATURE"];meshes=[o for o in bpy.context.scene.objects if o.type=="MESH"]
    require(len(rs)==len(meshes)==1,"Actual imported editable rig/skin object count")
    rig,mesh=rs[0],meshes[0];require(set(BONES)=={b.name for b in rig.data.bones},"Actual imported original names")
    # Only the new synthetic fixture import disables the stock Blender
    # optional Icosphere custom display mesh. Strict actual runtime skin
    # owner count and production validator are unchanged.
    require(all(b.custom_shape is None for b in rig.pose.bones),"Importer still generated custom bone display references")
    actions=sorted(a.name for a in bpy.data.actions)
    # Explicit fixture preparation only: new technical copy, not original
    # motion/pose admission. Remove imports' animation on the neutral copy.
    for o in (rig,mesh,rig.data,mesh.data,mesh.data.shape_keys):
        if o and o.animation_data:o.animation_data_clear()
    for b in rig.pose.bones:b.matrix_basis=I
    if mesh.data.shape_keys:
        for k in mesh.data.shape_keys.key_blocks:k.value=0
    for a in list(bpy.data.actions):bpy.data.actions.remove(a)
    orig_names=[rig.name,mesh.name];rig.name="TechnicalDeformRig";mesh.name="TechnicalRigMesh"
    # A separate artist control collection may exist in the project but
    # must never enter the selected native deformation export.
    bpy.ops.object.armature_add()
    control=bpy.context.object;control.name="TechnicalExcludedControlRig"
    for b in control.data.bones:b.use_deform=False
    bpy.context.view_layer.update()
    group_members=[("grasp-a","arm",["GraspA","GraspA_End"]),("grasp-b","arm",["GraspB","GraspB_End"]),("grasp-c","arm",["GraspC","GraspC_End"]),("grasp-d","arm",["GraspD","GraspD_End"]),("tail","tail",["TailPivot","TailLink","TailEnd"]),("wing-a","wing",["WingA","WingA_Ray1","WingA_Ray2"]),("wing-b","wing",["WingB","WingB_Ray1","WingB_Ray2"])]
    plan={"schema":H.SCHEMA,"rig_object":rig.name,"mesh_object":mesh.name,"bone_ids":[{"id":"b:"+n,"bone":n}for n in BONES],"semantic_groups":[{"id":id,"kind":kind,"root":"b:"+ns[0],"bones":["b:"+n for n in ns]}for id,kind,ns in group_members],"shape_targets":["TailAccent"],"excluded_control_objects":[control.name]}
    H.capture(plan)
    blend=out/"Fate-GenericNeutralDeform-Technical.blend";mp=out/"plan.json";H.write_new(mp,plan)
    bpy.context.preferences.filepaths.save_version=0;bpy.ops.wm.save_as_mainfile(filepath=str(blend))
    bs,plan_sha=sha(blend),sha(mp)
    prep={"source_glb_sha256":EXPECTED,"fixture_import_options":{"bone_heuristic":"BLENDER","disable_bone_shape":True,"reason":"Suppress optional hidden importer display mesh, not a skinned artist mesh"},"actual_imported_skin_objects":len(meshes),"actual_imported_armatures":len(rs),"actual_imported_custom_shape_references":0,"prior_verified_Blender_4_3_2_import_inventory":{"log_sha256":"3472e37d894c1e175a137c1daf21fc21b8a915513adc45d813af5f4432d5960b","extra_object":"Icosphere","type":"MESH","vertices":42,"polygons":80,"collection":"glTF_not_exported","hide_viewport":True,"hide_render":True,"selected":False,"actual_armature_custom_shape_reference_count":18,"is_skinned_geometry":False},"source_imported_actions_removed_on_new_neutral_copy":actions,"imported_object_names":orig_names,"new_blend_sha256":bs,"plan_sha256":plan_sha,"original_input_unchanged":sha(fixture)==EXPECTED,"art_accepted":False}
    check_fixture_preparation(prep)
    H.write_new(out/"fixture-preparation.json",prep)
    receipt=H.stage(blend,bs,mp,plan_sha,out/"staged")
    # Source negatives in the isolated opened copy; never save.
    rig,obj,w,tris=H.capture(plan)
    neg=[];q=copy.deepcopy(plan);q["bone_ids"][1]["id"]=q["bone_ids"][0]["id"];reject(lambda:H.capture(q),"duplicate stable ID",neg)
    q=copy.deepcopy(plan);q["semantic_groups"][0]["bones"].append("b:MissingBone");reject(lambda:H.capture(q),"unknown semantic member",neg)
    q=copy.deepcopy(plan);q["semantic_groups"]=[{"id":"bad","kind":"wing","root":"b:WingA","bones":["b:WingA","b:TailEnd"]}];reject(lambda:H.capture(q),"disconnected semantic branch",neg)
    reject(lambda:H.inputs(blend,"0"*64,mp,plan_sha),"stale exact source hash",neg)
    bone=rig.data.bones["Chassis"];bone.use_deform=False;reject(lambda:H.capture(plan),"nondeform ancestor in export graph",neg);bone.use_deform=True
    pb=rig.pose.bones["GraspA"];c=pb.constraints.new("COPY_LOCATION");reject(lambda:H.capture(plan),"unbaked constraint",neg);pb.constraints.remove(c)
    vg=obj.vertex_groups.new(name="UnresolvedControl");vg.add([0],.1,"REPLACE");reject(lambda:H.capture(plan),"control weight",neg);obj.vertex_groups.remove(vg)
    v=obj.data.vertices[0];before={obj.vertex_groups[g.group].name:float(g.weight)for g in v.groups}
    for n in before:obj.vertex_groups[n].remove([0])
    for n in BONES[:5]:obj.vertex_groups[n].add([0],.2,"REPLACE")
    reject(lambda:H.capture(plan),"actual five nonzero source influences",neg)
    for n in BONES[:5]:obj.vertex_groups[n].remove([0])
    for n,x in before.items():obj.vertex_groups[n].add([0],x,"REPLACE")
    require(H.capture(plan)[2]==w,"Actual restored neutral witness")
    raw=(out/"staged/character.glb").read_bytes()
    def bad_ibm(d,b):mutate_float(d,b,d["skins"][0]["inverseBindMatrices"],0,.02)
    def bad_weight(d,b):mutate_float(d,b,d["meshes"][0]["primitives"][0]["attributes"]["WEIGHTS_0"],0,-.25)
    def bad_delta(d,b):mutate_float(d,b,d["meshes"][0]["primitives"][0]["targets"][0]["POSITION"],0,.02)
    def bad_control(d,b):
        d["nodes"].append({"name":"TechnicalUnexpectedControl"});d["scenes"][0]["nodes"].append(len(d["nodes"])-1)
    def bad_parent(d,b):
        n={x["name"]:i for i,x in enumerate(d["nodes"])}
        d["nodes"][n["WingA"]]["children"].remove(n["WingA_Ray1"])
        d["nodes"][n["WingB"]]["children"].append(n["WingA_Ray1"])
    def bad_palette(d,b):j=d["skins"][0]["joints"];j[0],j[1]=j[1],j[0]
    def extra_joints(d,b):
        a=d["meshes"][0]["primitives"][0]["attributes"];a["JOINTS_2"]=a["JOINTS_0"]
    def extra_weights(d,b):
        a=d["meshes"][0]["primitives"][0]["attributes"];a["WEIGHTS_2"]=a["WEIGHTS_0"]
    def extra_uv(d,b):
        a=d["meshes"][0]["primitives"][0]["attributes"];count=d["accessors"][a["POSITION"]]["count"]
        # Add a real complete float32 VEC2 stream, not merely malformed
        # attribute type; the unsupported suffix itself must be denied.
        offset=len(b);b.extend(bytes(count*8));d["buffers"][0]["byteLength"]=len(b)
        i=len(d["bufferViews"]);d["bufferViews"].append({"buffer":0,"byteOffset":offset,"byteLength":count*8})
        a["TEXCOORD_2"]=len(d["accessors"]);d["accessors"].append({"bufferView":i,"componentType":5126,"count":count,"type":"VEC2"})
    for label,change in (("actual export IBM tamper",bad_ibm),("actual exported weight tamper",bad_weight),("actual exported position morph tamper",bad_delta),("actual exported control leakage",bad_control),("actual exported parent tamper",bad_parent),("actual exported palette reorder without corresponding IBM/weights",bad_palette),("actual unsupported JOINTS_2 stream",extra_joints),("actual unsupported WEIGHTS_2 stream",extra_weights),("actual unsupported TEXCOORD_2 float stream",extra_uv)):
        reject(lambda change=change:H.verify_export(glb_change(raw,change),w,tris),label,neg)
    require(sha(blend)==bs and sha(mp)==plan_sha and sha(fixture)==EXPECTED and H.verify_export(raw,w,tris)==receipt["proof"],"Actual inputs and positive proof unchanged")
    H.write_new(out/"actual-test-receipt.json",{"fixture_preparation":prep,"stage_receipt_sha256":sha(out/"staged/receipt.json"),"positive":receipt,"actual_negative_count":len(neg),"actual_negatives":neg,"source_unchanged":True,"art_accepted":False})
    print("ACTUAL GENERIC DEFORM RIG HANDOFF",len(BONES),len(group_members),len(neg))
def cold():
    td=json.loads((out/"actual-test-receipt.json").read_text());prep=td["fixture_preparation"]
    require(json.loads((out/"fixture-preparation.json").read_text())==prep,"Cold raw fixture preparation record mismatch")
    check_fixture_preparation(prep)
    p=H.cold(out/"Fate-GenericNeutralDeform-Technical.blend",prep["new_blend_sha256"],out/"plan.json",prep["plan_sha256"],out/"staged",td["stage_receipt_sha256"],out/"cold-receipt.json")
    require(p==td["positive"]["proof"]and sha(fixture)==EXPECTED,"Cold actual source/export proof")
    print("ACTUAL GENERIC DEFORM RIG COLD PASS")
if mode=="create":create()
elif mode=="cold":cold()
else:raise ValueError(mode)
