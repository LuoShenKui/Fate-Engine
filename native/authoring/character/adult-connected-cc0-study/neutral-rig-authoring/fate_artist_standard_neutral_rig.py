"""Trusted explicit Base v0 operator input -> fresh editable, nonstageable workfile.

Run in Blender background with autoexec disabled. No auto rig, transfer,
source mutation, rendered/posed acceptance, user-image or runtime export.
"""
import hashlib
import json
import math
import os
from pathlib import Path
import sys
import bpy
from mathutils import Vector, Matrix
sys.path.insert(0,str(Path(__file__).resolve().parent))
from standard_neutral_rig_contract import digest, need, read_json, validate_plan, validate_weights

SOURCE_PINS={"ed8691a698ff36013a35dcd01ef8a6174b587f7129de3f5cc92d5c99207b97c7","c7814e6fd877a920c9e9b08508896a6f0b5f4c84f6a847fe864c8960e6f0aa55"}
UPSTREAM="3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137"
NAMES={
    "body":("Fate_Artist_CC0_Adult_ConnectedBody_Draft","GEO-body_female_realistic","993306f67641f3a0ec6c78c43dba95aa6e0fa9857961c7d0ff03001253dae1fc",10582,10590),
    "eye.L":("Fate_Artist_CC0_Eye_L_Draft","GEO-body_female_realistic.eye.L","2b4eccc6bde103ad5cfc936bd9c7af0547a4df5a22c2c87503813bbe2a57481e",546,544),
    "eye.R":("Fate_Artist_CC0_Eye_R_Draft","GEO-body_female_realistic.eye.R","4b252b0adc5aa65552aeb9b089c64d71a33f718cf3c7731b12d1c69017849cf6",546,544)}
RIG="Fate_Standard_Neutral_Deform_Rig_DRAFT"
LANDMARKS="Fate_Standard_Neutral_Landmarks_DRAFT"

def sha(path):
    with path.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
def canonical(path):
    p=Path(path);need(p.is_absolute() and p.resolve(strict=True)==p and p.is_file() and not p.is_symlink(),"Canonical local input required");return p
def pin(path, expected):
    p=canonical(path);need(sha(p)==expected,"Exact operator input SHA mismatch");return p
def matrix(o):return [list(row) for row in o.matrix_world]
def source_state(scene, rig=None):
    result={};domains={}
    for role,(name,up,expected,vc,fc) in NAMES.items():
        o=scene.objects[name];m=o.data
        need(o.type=="MESH" and m.users==1 and o.mode=="OBJECT" and not o.animation_data and not o.constraints and not m.animation_data and not m.shape_keys and not m.materials,
             "Exact unique neutral authored source object required")
        need(o.get("source_upstream_object")==up and o.get("source_license")=="CC0" and o.get("source_upstream_blend_sha256")==UPSTREAM and o.get("fate_artist_draft_only"),
             "Missing exact CC0 source provenance")
        raw={"vertices":[list(v.co) for v in m.vertices],"faces":[list(p.vertices) for p in m.polygons]}
        need(digest(raw)==expected and len(m.vertices)==vc and len(m.polygons)==fc,"Raw source geometry changed")
        expected_mods=["MULTIRES"] if role=="body" else []
        actual=list(o.modifiers)
        if rig:
            need(actual and actual[-1].type=="ARMATURE" and actual[-1].object==rig and actual[-1].use_vertex_groups and
                 not actual[-1].use_bone_envelopes and not actual[-1].use_deform_preserve_volume and not actual[-1].vertex_group and
                 not actual[-1].use_multi_modifier and not actual[-1].invert_vertex_group and
                 actual[-1].show_viewport and actual[-1].show_render,
                 "Expected explicit ordinary LBS modifier")
            actual=actual[:-1]
        else:need(not o.vertex_groups,"Source already weighted")
        need([x.type for x in actual]==expected_mods,"Unexpected source modifier")
        mods=[{"name":x.name,"type":x.type,"levels":x.levels,"render_levels":x.render_levels,
               "total_levels":x.total_levels,"show_viewport":x.show_viewport,"show_render":x.show_render} for x in actual]
        if role=="body":need(mods==[{"name":"Multires","type":"MULTIRES","levels":3,"render_levels":3,"total_levels":3,"show_viewport":True,"show_render":True}],"Source Multires settings changed")
        uv={u.name:digest([list(v.uv) for v in u.data]) for u in m.uv_layers}
        if role=="body":need(uv=={"UVMap":"dc30037c7833fa4976ce245f457f5a78ed933251b5034086c457f11aaec9b6f9"},"Source body UV changed")
        need((o.parent is None if role=="body" else o.parent==scene.objects[NAMES["body"][0]]),"Source body/eye parent relationship changed")
        result[role]={"name":name,"geometry_sha256":expected,"uv":uv,"matrix_world":matrix(o),
                      "parent":o.parent.name if o.parent else None,"source_modifiers":mods}
        m.calc_loop_triangles()
        domains[role]={"vertices":[tuple(o.matrix_world@v.co) for v in m.vertices],
                       "triangles":{tuple(t.vertices) for t in m.loop_triangles},
                       "edges":[tuple(e.vertices) for e in m.edges]}
    return result,domains

def checked_open(path, painted=False):
    # Trusted local file, not a sandbox. Inspect saved image inventory before loading
    # any image bytes; no library data is appended.
    with bpy.data.libraries.load(str(path),link=False) as (src,dst):
        need(set(src.images)<={"Render Result"},"Unexpected saved image datablock")
    need(bpy.ops.wm.open_mainfile(filepath=str(path),use_scripts=False)=={"FINISHED"},"Actual source open did not finish")
    s=bpy.context.scene
    need(Path(bpy.data.filepath).resolve()==path and not bpy.context.preferences.filepaths.use_scripts_auto_execute and not bpy.data.use_autopack,
         "Trusted no-autoexec nonpacked source required")
    for im in bpy.data.images:
        need(im.name=="Render Result" and im.type=="RENDER_RESULT" and im.source=="VIEWER" and not im.filepath and
             not im.packed_file and not im.packed_files and not im.has_data and tuple(im.size)==(0,0),
             "Only recognized empty builtin Render Result allowed")
    allowed=("MESH","CAMERA","ARMATURE","EMPTY") if painted else ("MESH","CAMERA")
    need(not bpy.data.libraries and not bpy.data.texts and len(bpy.data.scenes)==1 and set(bpy.data.objects)==set(s.objects) and
         {o.name for o in s.objects if o.type=="MESH"}=={v[0] for v in NAMES.values()} and all(o.type in allowed for o in s.objects) and
         set(bpy.data.meshes)=={o.data for o in s.objects if o.type=="MESH"} and
         set(bpy.data.cameras)=={o.data for o in s.objects if o.type=="CAMERA"} and
         set(bpy.data.armatures)=={o.data for o in s.objects if o.type=="ARMATURE"} and
         len(bpy.data.armatures)==int(painted) and not bpy.data.actions and not bpy.data.materials and
         not bpy.data.node_groups and not bpy.data.curves and not bpy.data.lights and
         not s.animation_data and (s.world is None or not s.world.animation_data),
         "Unexpected external, private, animated or unrelated source content")
    need(not s.get("fate_workspace_stageable") and not s.get("fate_art_accepted") and not s.get("fate_native_accepted"),
         "Explicit nonstageable source required")
    need(s.get("fate_standard_neutral_rig_draft") if painted else s.get("fate_cc0_standard_anatomy_base_candidate"),
         "Explicit source draft marker required")
    bpy.context.view_layer.update()
    return s

def open_source(path):
    return checked_open(path)

def camera_state(s):
    result={}
    for o in s.objects:
        if o.type=="CAMERA":
            need(not o.animation_data and not o.data.animation_data and not o.constraints,"Unexpected animated review camera")
            result[o.name]={"matrix_world":matrix(o),"type":o.data.type,"ortho_scale":o.data.ortho_scale}
    return result

def actual_weights(o,v):
    observed={};slots=set()
    for g in v.groups:
        need(0<=g.group<len(o.vertex_groups) and g.group not in slots and math.isfinite(g.weight) and 0<=g.weight<=1,
             "Actual painted vertex has invalid or duplicate group slot")
        slots.add(g.group)
        if g.weight>0:observed[o.vertex_groups[g.group].name]=float(g.weight)
    return observed

def verify_rig(rig,bones):
    need(rig.type=="ARMATURE" and rig.data.users==1 and not rig.parent and not rig.constraints and not rig.animation_data and not rig.data.animation_data and rig.mode=="OBJECT" and rig.data.pose_position=="POSE" and
         rig.matrix_world==Matrix.Identity(4) and len(rig.data.bones)==len(bones),"Actual unique neutral armature inventory differs")
    eye_ids={}
    for b in bones:
        actual=rig.data.bones.get(b["id"]);pose=rig.pose.bones.get(b["id"])
        need(actual is not None and pose is not None and (actual.parent.name if actual.parent else None)==b["parent"] and
             actual.use_deform==b["deform"] and actual.bbone_segments==1 and actual.inherit_scale=="FULL" and
             actual.use_inherit_rotation and actual.use_local_location and not actual.use_relative_parent and actual.get("fate_semantic_role")==b["role"] and
             (actual.head_local-Vector(b["head_m"])).length<=2e-6 and (actual.tail_local-Vector(b["tail_m"])).length<=2e-6 and
             (actual.matrix_local.to_3x3().col[2]-Vector(b["roll"])).length<=2e-5,
             "Actual Blender rest bone/axis/parent differs from explicit plan")
        need(not pose.constraints and pose.matrix_basis==Matrix.Identity(4),"Actual neutral pose required")
        if b["role"] in ("eye.L","eye.R"):eye_ids[b["role"]]=b["id"]
    return eye_ids

def verify_landmarks(scene,plan):
    expected={row["id"]:(i,row) for i,row in enumerate(plan["landmarks"])}
    actual=[o for o in scene.objects if o.type=="EMPTY"]
    need(len(actual)==len(expected),"Actual authored landmark object inventory differs")
    for o in actual:
        key=o.get("fate_landmark_id");entry=expected.pop(key,None)
        need(entry is not None and o.name=="RigLandmark.%03d"%entry[0] and o.parent is None and not o.animation_data and not o.constraints and
             o.hide_render and (o.location-Vector(entry[1]["position_m"])).length<=2e-6,"Actual editable landmark differs from source plan")
    need(not expected,"Missing authored landmark")

def build(scene,bones,weights,plan):
    collection=bpy.data.collections.new(RIG);scene.collection.children.link(collection)
    data=bpy.data.armatures.new(RIG);rig=bpy.data.objects.new(RIG,data);collection.objects.link(rig)
    rig.show_in_front=True;rig.matrix_world=Matrix.Identity(4)
    marks=bpy.data.collections.new(LANDMARKS);scene.collection.children.link(marks)
    for i,row in enumerate(plan["landmarks"]):
        name="RigLandmark.%03d"%i;o=bpy.data.objects.new(name,None);marks.objects.link(o)
        need(o.name==name,"Unexpected renamed landmark")
        o.empty_display_type="SPHERE";o.empty_display_size=.005;o.show_in_front=True;o.hide_render=True
        o.location=Vector(row["position_m"]);o["fate_landmark_id"]=row["id"]
    verify_landmarks(scene,plan)
    for o in bpy.context.selected_objects:o.select_set(False)
    bpy.context.view_layer.objects.active=rig;rig.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    for b in bones:
        bone=data.edit_bones.new(b["id"]);need(bone.name==b["id"],"Unexpected renamed actual bone")
        bone.head=Vector(b["head_m"]);bone.tail=Vector(b["tail_m"]);bone.align_roll(Vector(b["roll"]))
        if b["parent"] is not None:bone.parent=data.edit_bones[b["parent"]]
        bone.use_connect=False;bone.use_deform=b["deform"];bone.bbone_segments=1;bone.inherit_scale="FULL"
    bpy.ops.object.mode_set(mode="OBJECT")
    for b in bones:data.bones[b["id"]]["fate_semantic_role"]=b["role"]
    eye_ids=verify_rig(rig,bones)
    for role,(name,*_) in NAMES.items():
        o=scene.objects[name]
        ids=[b["id"] for b in bones if b["deform"] and b["role"] not in ("eye.L","eye.R")] if role=="body" else [eye_ids[role]]
        groups={k:o.vertex_groups.new(name=k) for k in ids}
        need(all(k==g.name for k,g in groups.items()),"Unexpected renamed actual weight group")
        if role!="body":groups[eye_ids[role]].add(list(range(len(o.data.vertices))),1.0,"REPLACE")
        elif weights:
            for i,values in weights.items():
                for k,w in values.items():groups[k].add([i],w,"REPLACE")
        mod=o.modifiers.new(name="Fate authored neutral LBS",type="ARMATURE")
        mod.object=rig;mod.use_vertex_groups=True;mod.use_bone_envelopes=False;mod.use_deform_preserve_volume=False
        mod.use_multi_modifier=False;mod.invert_vertex_group=False;mod.show_viewport=True;mod.show_render=True
        # Keep original parent/world transforms and Multires stack untouched.
        for v in o.data.vertices:
            observed=actual_weights(o,v)
            expected={eye_ids[role]:1.} if role!="body" else weights[v.index] if weights else {}
            need(set(observed)==set(expected) and all(abs(observed[k]-expected[k])<=1e-7 for k in expected),"Actual explicit body or rigid eye weights differ")
    bpy.context.view_layer.update()
    return rig

def extract_painted(source,source_sha,witness,before,cams,meshes,bones,plan_path,plan_sha,plan,argv):
    # Artist already painted a separately saved, explicitly pinned workfile.
    # This command reads actual groups and builds the bounded JSON entry,
    # without altering/re-saving either Blender source.
    painted=pin(argv[5],argv[6]);regions_path=pin(argv[7],argv[8]);regions,regions_sha=read_json(regions_path,8*1024*1024)
    need(regions_sha==argv[8] and type(regions) is dict and set(regions)=={"schema","source_witness_sha256","plan_sha256","regions","vertex_regions"} and
         regions["schema"]=="fate.artist.standard-neutral-body-regions.v1" and regions["source_witness_sha256"]==witness and regions["plan_sha256"]==plan_sha,
         "Exact painted-region plan required")
    s=checked_open(painted,painted=True)
    rig=s.objects[RIG];eyes=verify_rig(rig,bones);verify_landmarks(s,plan);bpy.context.view_layer.update()
    after,_=source_state(s,rig)
    need(after==before and camera_state(s)==cams,"Painted derivative changed protected raw source")
    body=s.objects[NAMES["body"][0]]
    expected={b["id"] for b in bones if b["deform"] and b["role"] not in ("eye.L","eye.R")}
    need({g.name for g in body.vertex_groups}==expected,"Painted body group inventory differs from exact rig")
    for role in ("eye.L","eye.R"):
        eye=s.objects[NAMES[role][0]]
        need(len(eye.vertex_groups)==1 and eye.vertex_groups[0].name==eyes[role] and all(
            len(v.groups)==1 and v.groups[0].group==0 and v.groups[0].weight==1. for v in eye.data.vertices),"Independent rigid eye ownership changed")
    region_rows=regions["vertex_regions"]
    need(type(region_rows) is list and len(region_rows)==len(body.data.vertices),"One explicit topology region per body vertex required")
    doc={"schema":"fate.artist.standard-neutral-body-weights.v1","plan_sha256":plan_sha,"source_witness_sha256":witness,
         "regions":regions["regions"],"vertices":[{"vertex":v.index,"region":region_rows[v.index],
           "influences":[{"bone":k,"weight":w} for k,w in actual_weights(body,v).items()]} for v in body.data.vertices]}
    validate_weights(doc,plan_sha,witness,bones,len(meshes["body"]["vertices"]),meshes["body"]["edges"])
    need(sha(source)==source_sha and sha(plan_path)==plan_sha and sha(painted)==argv[6] and sha(regions_path)==regions_sha,"Operator source changed during extraction")
    out=Path(argv[9]);need(out.is_absolute() and out==out.parent.resolve()/out.name and out.parent.is_dir() and not out.exists() and not out.is_symlink(),"Fresh private weight JSON required")
    with private_json(out) as f:json.dump(doc,f,sort_keys=True,indent=2,allow_nan=False);f.write("\n")
    print(json.dumps({"kind":"actual_artist_painted_weight_extraction_unreviewed","weights_sha256":sha(out),"painted_sha256":argv[6],
                      "source_unchanged":True,"native_accepted":False,"art_accepted":False,"stageable":False},sort_keys=True))

def private_json(path):
    return os.fdopen(os.open(path,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600),"w",encoding="utf-8")

def main(argv):
    need(len(argv) in (3,6,8,10),"witness BASE SHA | rig BASE SHA PLAN SHA OUT | weighted BASE SHA PLAN SHA WEIGHTS SHA OUT | extract BASE SHA PLAN SHA PAINTED SHA REGIONS SHA OUT_JSON")
    mode=argv[0];need((mode=="witness" and len(argv)==3) or (mode=="rig" and len(argv)==6) or (mode=="weighted" and len(argv)==8) or (mode=="extract" and len(argv)==10),"Explicit operation required")
    need(argv[2] in SOURCE_PINS,"Choose an exact known Base v0 workfile; revised sources need separate review")
    source=pin(argv[1],argv[2]);scene=open_source(source)
    before,meshes=source_state(scene);cams=camera_state(scene);witness=digest(before)
    if mode=="witness":
        # Private operator reads actual geometry in Blender; public log only
        # hashes; no full coordinates or images in the receipt.
        print(json.dumps({"source_sha256":argv[2],"source_witness_sha256":witness,"raw_source":before,
                          "rigged":False,"source_unchanged":sha(source)==argv[2]},sort_keys=True));return
    plan_path=pin(argv[3],argv[4]);plan,plan_sha=read_json(plan_path,1024*1024)
    need(plan_sha==argv[4],"Plan changed during read")
    bones=validate_plan(plan,argv[2],witness,meshes)
    if mode=="extract":extract_painted(source,argv[2],witness,before,cams,meshes,bones,plan_path,plan_sha,plan,argv);return
    weights=None;weights_path=None;weights_sha=None
    if mode=="weighted":
        weights_path=pin(argv[5],argv[6]);weight_doc,weights_sha=read_json(weights_path,16*1024*1024)
        need(weights_sha==argv[6],"Weights changed during read")
        weights=validate_weights(weight_doc,plan_sha,witness,bones,len(meshes["body"]["vertices"]),meshes["body"]["edges"])
    out=Path(argv[-1]);need(out.is_absolute() and out==out.parent.resolve()/out.name and out.parent.is_dir() and not out.exists() and not out.is_symlink(),"Fresh canonical output folder required")
    # No filesystem publication before complete input validation.
    rig=build(scene,bones,weights,plan)
    after,_=source_state(scene,rig)
    need(after==before and camera_state(scene)==cams,"Source raw geometry, transform, UV, parent, Multires settings or cameras changed")
    need(sha(source)==argv[2] and sha(plan_path)==plan_sha and (weights_path is None or sha(weights_path)==weights_sha),"Source or operator inputs drifted")
    scene["fate_workspace_stageable"]=False;scene["fate_art_accepted"]=False
    scene["fate_standard_neutral_rig_draft"]=True;scene["fate_standard_neutral_body_weights_complete"]=bool(weights)
    out.mkdir(mode=0o700)
    target=out/"Fate-Standard-Neutral-Deform-Rig-DRAFT.blend"
    bpy.context.preferences.filepaths.save_version=0
    need(bpy.ops.wm.save_as_mainfile(filepath=str(target),compress=True)=={"FINISHED"},"Actual private rig save did not finish")
    need(sha(source)==argv[2] and sha(plan_path)==plan_sha and (weights_path is None or sha(weights_path)==weights_sha),"Source or operator inputs changed on save")
    receipt={"kind":"fate.standard-neutral-deform-rig.unreviewed-draft.v1","source_sha256":argv[2],"source_witness_sha256":witness,
      "plan_sha256":plan_sha,"weights_sha256":weights_sha,"output_sha256":sha(target),"bones":len(bones),
      "ordinary_LBS":True,"raw_source_state_preserved":True,"body_weights_complete":bool(weights),"eye_rigid_weights_exact":True,
      "evaluated_rest_or_pose_verified":False,"cold_reopen_verified":False,"native_accepted":False,"art_accepted":False,"stageable":False}
    with private_json(out/"rig-draft-receipt.json") as f:json.dump(receipt,f,sort_keys=True,indent=2,allow_nan=False);f.write("\n")
    print(json.dumps(receipt,sort_keys=True))

if __name__=="__main__":
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and sys.argv.count("--")==1,"Fresh background CLI only")
    f=sys.argv[1:sys.argv.index("--")]
    need(f[:-1]==["--factory-startup","-b","--disable-autoexec","-t","1","--python-exit-code","2","--python"] and
         Path(f[-1]).resolve(strict=True)==Path(__file__).resolve(strict=True),"Exact isolated startup only")
    main(sys.argv[sys.argv.index("--")+1:])
