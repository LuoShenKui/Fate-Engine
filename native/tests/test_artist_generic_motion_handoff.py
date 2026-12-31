"""Real authored Blender Action fixtures on exact reviewed original
technical arbitrary-deform neutral source. Not character animation art.
"""
import bpy,sys,json,math,copy,hashlib
from pathlib import Path
from mathutils import Quaternion
source,canonical,mode,base_dir,out=sys.argv[sys.argv.index("--")+1:]
sys.path[:0]=[source,canonical]
import fate_artist_generic_motion_handoff as M
H=M.H
BASE=Path(base_dir);OUT=Path(out)
BASE_SHA="34af655b41f84067d0628b299d4d6550f7df24c35db0ce0a15a33d26f50ca997"
PLAN_SHA="18d3d78fe0942ba7a66933b74ff4caa16e816d80242d8bb9579279e626f56513"
GLB_SHA="f503a599050f25f01a827ff226faf3c156471b4c5af94fd2ba3f171d931799f8"
RECEIPT_SHA="b8ad5f41322554340eac1ffceadb8f4b898a0ff30c423973d46bba4fc2450f2b"
FR=[1,4,7,10,13]
# Artist-like actual Blender pose curves on technical owner fixture. Source
# only, explicitly authored test keys, not a generator/art adoption claim.
CLIPS=[
 ("grasp-a","TechnicalGraspAction",["GraspA","GraspA_End"],[(0,0,1),(1,0,0)],[(0,30,65,-18,0),(0,-20,-45,12,0)]),
 ("tail","TechnicalTailAction",["TailPivot","TailLink","TailEnd"],[(0,1,0),(1,0,0),(0,0,1)],[(0,-24,50,-30,0),(0,15,-40,25,0),(0,35,70,-10,0)]),
 ("wing-a","TechnicalWingAction",["WingA","WingA_Ray1","WingA_Ray2"],[(1,0,0),(0,0,1),(0,1,0)],[(0,35,80,16,0),(0,-22,-58,15,0),(0,15,44,-15,0)])]
def sha(p):return hashlib.sha256(Path(p).read_bytes()).hexdigest()
def require(ok,msg):assert ok,msg
def reject(fn,label,neg):
    try:fn()
    except (ValueError,RuntimeError,TypeError,KeyError,IndexError)as e:neg.append({"case":label,"reason":str(e)});return
    raise AssertionError("Actual negative unexpectedly accepted: "+label)
def base_args():
    return [BASE/"Fate-GenericNeutralDeform-Technical.blend",BASE_SHA,BASE/"plan.json",PLAN_SHA,BASE/"staged",RECEIPT_SHA]
def exact_base():
    require(sha(BASE/"staged/character.glb")==GLB_SHA,"Pinned actual neutral GLB")
    return M.load_neutral(*base_args())
def make_clip(spec):
    gid,action,bones,axes,angles=spec
    bpy.ops.wm.open_mainfile(filepath=str(BASE/"Fate-GenericNeutralDeform-Technical.blend"),use_scripts=False)
    rig=bpy.data.objects["TechnicalDeformRig"];scene=bpy.context.scene
    require(not rig.animation_data,"Exact neutral rig required")
    scene.render.fps=12;scene.render.fps_base=1;scene.frame_start=FR[0];scene.frame_end=FR[-1]
    rig.animation_data_create();ac=bpy.data.actions.new(action);rig.animation_data.action=ac
    for n in bones:rig.pose.bones[n].rotation_mode="QUATERNION"
    for j,f in enumerate(FR):
        scene.frame_set(f)
        for n,a,an in zip(bones,axes,angles):
            b=rig.pose.bones[n];b.rotation_quaternion=Quaternion(a,math.radians(an[j]))
            require(b.keyframe_insert(data_path="rotation_quaternion",frame=f,group=n),"Actual Blender authored key insertion")
    for fc in ac.fcurves:
        for k in fc.keyframe_points:k.interpolation="LINEAR"
        fc.extrapolation="CONSTANT"
    scene.frame_set(FR[0]);bpy.context.view_layer.update()
    folder=OUT/gid;folder.mkdir()
    source=folder/"action.blend";bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(source))
    p={"schema":M.SCHEMA,"group_id":gid,"track_ids":["b:"+n for n in bones],"action":action,"fps":12,"frames":FR}
    mp=folder/"motion-plan.json";H.write_new(mp,p)
    args=base_args()+[source,sha(source),mp,sha(mp)]
    rec=M.stage(args,folder/"unsigned")
    require(rec["neutral_source_correspondence"] and len(rec["actual_pose_samples"])==9 and rec["selected_track_names"]==bones and rec["neutral_glb_sha256"]==GLB_SHA,"Actual exported independent branch source proof")
    # Exact source fixture action first/last are copied rest offsets.
    return {"group":gid,"action_source_sha256":sha(source),"plan_sha256":sha(mp),"stage_receipt_sha256":sha(folder/"unsigned/receipt.json"),"motion_json_sha256":sha(folder/"unsigned/motion.json"),"proof":rec}
def create():
    OUT.mkdir(exist_ok=False);baseplan,w,raw,proof=exact_base()
    results=[make_clip(s)for s in CLIPS]
    folder=OUT/CLIPS[0][0];doc=json.loads((folder/"motion-plan.json").read_text());negative=[]
    def reset():
        bpy.ops.wm.open_mainfile(filepath=str(folder/"action.blend"),use_scripts=False);bpy.context.view_layer.update()
        rig=bpy.data.objects["TechnicalDeformRig"];return rig,rig.animation_data.action
    def run(modify,label,doc2=doc):
        rig,ac=reset();modify(rig,ac)
        reject(lambda:M.review_loaded(baseplan,w,raw,proof,doc2),label,negative)
    q=copy.deepcopy(doc);q["track_ids"].append("b:TailPivot");run(lambda r,a:None,"actual semantic group does not own track",q)
    q=copy.deepcopy(doc);q["track_ids"].append(q["track_ids"][0]);run(lambda r,a:None,"duplicate explicit track",q)
    reject(lambda:M.review(base_args()+[folder/"action.blend","0"*64,folder/"motion-plan.json",sha(folder/"motion-plan.json")]),"stale exact action source",negative)
    def trans(r,a):r.pose.bones["GraspA"].keyframe_insert(data_path="location",frame=1)
    run(trans,"actual even constant translation curve forbidden")
    def euler(r,a):
        b=r.pose.bones["GraspA"];b.rotation_mode="XYZ";b.keyframe_insert(data_path="rotation_euler",frame=1)
    run(euler,"actual Euler source curve forbidden")
    run(lambda r,a:a.fcurves.remove(a.fcurves[0]),"actual missing quaternion component")
    def nonlinear(r,a):a.fcurves[0].keyframe_points[1].interpolation="BEZIER"
    run(nonlinear,"actual nonlinear quaternion curve")
    def time_edit(r,a):a.fcurves[0].keyframe_points[1].co.x+=.25
    run(time_edit,"actual fractional/mismatched key clock")
    def sign(r,a):
        p=r.pose.bones["GraspA"].path_from_id("rotation_quaternion")
        for f in a.fcurves:
            if f.data_path==p:f.keyframe_points[1].co.y*=-1
    run(sign,"actual quaternion sign discontinuity")
    def loop(r,a):
        p=r.pose.bones["GraspA"].path_from_id("rotation_quaternion")
        for f in a.fcurves:
            if f.data_path==p:f.keyframe_points[-1].co.y=f.keyframe_points[2].co.y
    run(loop,"actual loop endpoint not first key")
    def extra(r,a):
        b=r.pose.bones["GraspB"];b.rotation_mode="QUATERNION";b.keyframe_insert(data_path="rotation_quaternion",frame=1)
    run(extra,"actual outside-group FCurve")
    run(lambda r,a:r.pose.bones["GraspA"].constraints.new("COPY_ROTATION"),"actual unresolved pose constraint")
    run(lambda r,a:r.pose.bones["GraspA"].driver_add("location",0),"actual unresolved pose driver")
    run(lambda r,a:r.animation_data.nla_tracks.new(),"actual unresolved NLA owner")
    def dirty(r,a):r.pose.bones["GraspA"].rotation_quaternion=Quaternion((0,1,0),.2)
    run(dirty,"actual observable in-process unkeyed pose edit")
    def morph(r,a):
        o=bpy.data.objects["TechnicalRigMesh"];o.data.shape_keys.key_blocks["TailAccent"].data[0].co.x+=.01
    run(morph,"actual altered neutral source morph")
    def weights(r,a):
        o=bpy.data.objects["TechnicalRigMesh"];v=o.data.vertices[0]
        for k in list(v.groups):o.vertex_groups[k.group].remove([0])
        o.vertex_groups["WingB"].add([0],1,"REPLACE")
    run(weights,"actual altered neutral source weight")
    require(sha(BASE/"Fate-GenericNeutralDeform-Technical.blend")==BASE_SHA and sha(BASE/"staged/character.glb")==GLB_SHA,"Exact neutral inputs unchanged after entire source test")
    H.write_new(OUT/"actual-motion-test-receipt.json",{"kind":"actual_original_technical_generic_actions","base_glb_sha256":GLB_SHA,"clips":results,"actual_negative_count":len(negative),"negatives":negative,"source_unchanged":True,"native_signed":False,"art_accepted":False})
    print("ACTUAL GENERIC DCC MOTION",len(results),sum(len(x["proof"]["actual_pose_samples"])for x in results),len(negative))
def cold():
    d=json.loads((OUT/"actual-motion-test-receipt.json").read_text())
    actual=[]
    for r in d["clips"]:
        p=OUT/r["group"];args=base_args()+[p/"action.blend",r["action_source_sha256"],p/"motion-plan.json",r["plan_sha256"]]
        q=M.cold(args,p/"unsigned",r["stage_receipt_sha256"],p/"cold-receipt.json");require(q==r["proof"],"Cold exact action/candidate review mismatch");actual.append(r["group"])
    H.write_new(OUT/"actual-cold-receipt.json",{"exact_cold_clips":actual,"all_source_files_unchanged":True,"native_signed":False,"art_accepted":False})
    print("ACTUAL GENERIC DCC MOTION COLD PASS",len(actual))
if mode=="create":create()
elif mode=="cold":cold()
else:raise ValueError(mode)
