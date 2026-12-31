"""Actual one-branch Blender display-scale technical study, not native art."""
import bpy,sys,copy
from pathlib import Path
source,canonical,mode,base_dir,bake_dir,out=sys.argv[sys.argv.index("--")+1:]
sys.path[:0]=[source,canonical]
import fate_artist_generic_display_scale as D
M=D.M;H=D.H
BASE=Path(base_dir);BAKE=Path(bake_dir);OUT=Path(out)
BASE_SHA="34af655b41f84067d0628b299d4d6550f7df24c35db0ce0a15a33d26f50ca997"
PLAN_SHA="18d3d78fe0942ba7a66933b74ff4caa16e816d80242d8bb9579279e626f56513"
GLB_SHA="f503a599050f25f01a827ff226faf3c156471b4c5af94fd2ba3f171d931799f8"
RECEIPT_SHA="b8ad5f41322554340eac1ffceadb8f4b898a0ff30c423973d46bba4fc2450f2b"
BAKED_SHA="9bcc256cdd2cfd5bd5f6f0eb4a31158cf1bc1aa53667218ca23e3f14857b7aec"
MOTION_PLAN_SHA="77b3dc2412ccd85963ea35afdb9bd5d66cadb053d4ceb983bcb480fa6be82901"
MOTION_RECEIPT_SHA="cedbe442e0b3851390b4da144125e651aa3c9d8367f41fa3e8a5e60230b4b28a"
MOTION_SHA="c1d0b98ff48d9c98ec5f16aa01608b59984b36a09fa08643677d1841c62249f3"
BAKE_RECEIPT_SHA="d24dbddc12011d6cffdc2d21c7bfdec63ba2ca4cf516a710212a36ed4c3c9a8c"
SCALES=[(1,1,1),(.85,1.2,.95),(1.25,.75,1.1),(.95,1.15,.85),(1,1,1)]
def sha(p):return H.sha(Path(p).read_bytes())
def need(x,msg):assert x,msg
def base_args():return [BASE/"Fate-GenericNeutralDeform-Technical.blend",BASE_SHA,BASE/"plan.json",PLAN_SHA,BASE/"staged",RECEIPT_SHA]
def rotation_args():
    need(sha(BASE/"staged/character.glb")==GLB_SHA and sha(BAKE/"receipt.json")==BAKE_RECEIPT_SHA and sha(BAKE/"unsigned/motion.json")==MOTION_SHA,"Exact actual generic control bake owners")
    return base_args()+[BAKE/"baked.blend",BAKED_SHA,BAKE/"motion-plan.json",MOTION_PLAN_SHA,BAKE/"unsigned",MOTION_RECEIPT_SHA]
def create():
    args=rotation_args();base,w,raw,proof=M.load_neutral(*args[:6])
    mr=H.document((BAKE/"unsigned/receipt.json").read_bytes());motion=H.document((BAKE/"motion-plan.json").read_bytes())
    prior=(BAKE/"unsigned/motion.json").read_bytes();fr=motion["frames"]
    root="WingA"
    doc={"schema":D.SCHEMA,"root_id":"b:WingA","protected_bone_ids":[k for k,b in w["bones"].items()if b["bone"]not in ("WingA","WingA_Ray1","WingA_Ray2")],"physics":"none"}
    OUT.mkdir(exist_ok=False)
    bpy.ops.wm.open_mainfile(filepath=str(BAKE/"baked.blend"),use_scripts=False);bpy.context.view_layer.update()
    baseline=D.collect_baseline(base,w,motion)
    rig=bpy.data.objects[base["rig_object"]];b=rig.pose.bones[root]
    # No inherit-mode changes: the actual reviewed original must support FULL.
    need(all(rig.data.bones[n].inherit_scale=="FULL"for n in ("WingA","WingA_Ray1","WingA_Ray2")),"Original branch must already use FULL inheritance")
    for f,s in zip(fr,SCALES):
        D.set_frame(f);b.scale=s;need(b.keyframe_insert(data_path="scale",frame=f,group=root),"Real local scale Action key")
    path=b.path_from_id("scale")
    for c in rig.animation_data.action.fcurves:
        if c.data_path==path:
            c.extrapolation="CONSTANT"
            for k in c.keyframe_points:k.interpolation="LINEAR"
    D.set_frame(fr[0]);bpy.context.preferences.filepaths.save_version=0
    p=OUT/"scaled-source.blend";dp=OUT/"display-plan.json"
    bpy.ops.wm.save_as_mainfile(filepath=str(p));H.write_new(dp,doc)
    review_args=args+[p,sha(p),dp,sha(dp)]
    r=D.review(review_args);need(len(r["samples"])==9 and r["actual_descendant_world_affine_observed"]and r["source_fk_max_delta"]<=H.EPS_REST and r["source_skin_max_delta"]<=H.EPS_REST,"Actual branch/full skin/affine proof")
    H.write_new(OUT/"receipt.json",r)
    neg=[]
    def reset():
        bpy.ops.wm.open_mainfile(filepath=str(p),use_scripts=False);bpy.context.view_layer.update();rig=bpy.data.objects[base["rig_object"]];return rig,rig.animation_data.action
    def reject(fn,label):
        try:fn()
        except (ValueError,RuntimeError,TypeError,KeyError,IndexError)as e:neg.append({"case":label,"reason":str(e)});return
        raise AssertionError("Unexpected actual negative pass: "+label)
    def run(change,label,d=doc):
        rig,ac=reset();change(rig,ac);bpy.context.view_layer.update()
        reject(lambda:D.scaled_loaded(base,w,raw,proof,motion,d,baseline,prior,mr),label)
    d=copy.deepcopy(doc);d["root_id"]="b:Chassis";run(lambda *a:None,"root bone prohibited",d)
    d=copy.deepcopy(doc);d["protected_bone_ids"].append("b:WingA_Ray1");run(lambda *a:None,"protected descendant",d)
    d=copy.deepcopy(doc);d["physics"]="jolt";run(lambda *a:None,"physics request denied",d)
    run(lambda r,a:setattr(r.data.bones["WingA_Ray1"],"inherit_scale","NONE"),"actual non-FULL child")
    def scale_curve(r,a,i=0):return next(c for c in a.fcurves if c.data_path==r.pose.bones[root].path_from_id("scale")and c.array_index==i)
    run(lambda r,a:scale_curve(r,a).keyframe_points[1].co.__setattr__("y",1.3),"scale greater than 1.25")
    run(lambda r,a:scale_curve(r,a).keyframe_points[1].co.__setattr__("y",.7),"scale below .75")
    run(lambda r,a:scale_curve(r,a).keyframe_points[1].co.__setattr__("y",-.8),"negative scale")
    run(lambda r,a:scale_curve(r,a).keyframe_points[1].__setattr__("interpolation","BEZIER"),"nonlinear scale curve")
    run(lambda r,a:scale_curve(r,a).keyframe_points[1].co.__setattr__("x",4.5),"fractional scale clock")
    run(lambda r,a:a.fcurves.remove(scale_curve(r,a)),"missing actual scale axis")
    run(lambda r,a:r.pose.bones["WingA_Ray1"].keyframe_insert(data_path="scale",frame=1),"unexpected child scale curve")
    run(lambda r,a:r.pose.bones[root].keyframe_insert(data_path="location",frame=1),"unexpected translation curve")
    run(lambda r,a:r.pose.bones[root].constraints.new("COPY_ROTATION"),"unexpected unresolved constraint")
    run(lambda r,a:scale_curve(r,a).keyframe_points[-1].co.__setattr__("y",1.1),"nonneutral terminal scale")
    def rot(r,a):
        path=r.pose.bones[root].path_from_id("rotation_quaternion");c=next(x for x in a.fcurves if x.data_path==path and x.array_index==1);c.keyframe_points[2].co.y+=.1
    run(rot,"underlying rotation changed")
    reject(lambda:D.review(args+[p,"0"*64,dp,sha(dp)]),"stale scaled source")
    reject(lambda:D.review(args+[p,sha(p),dp,"0"*64]),"stale display plan")
    H.write_new(OUT/"actual-test.json",{"receipt_sha256":sha(OUT/"receipt.json"),"scaled_source_sha256":sha(p),"display_plan_sha256":sha(dp),"actual_samples":len(r["samples"]),"actual_negatives":neg,"underlying_bake_receipt_sha256":BAKE_RECEIPT_SHA,"native_component_tested":False,"project_admitted":False,"art_accepted":False})
    print("ACTUAL DCC DISPLAY SCALE",len(r["samples"]),len(neg))
def cold():
    t=H.document((OUT/"actual-test.json").read_bytes());p=OUT/"scaled-source.blend";dp=OUT/"display-plan.json"
    r=D.review(rotation_args()+[p,t["scaled_source_sha256"],dp,t["display_plan_sha256"]]);need(H.canonical(r)==(OUT/"receipt.json").read_bytes()and sha(OUT/"receipt.json")==t["receipt_sha256"],"Actual cold witness differs")
    H.write_new(OUT/"cold.json",{"exact_cold_review":True,"receipt_sha256":t["receipt_sha256"]});print("ACTUAL DCC DISPLAY SCALE COLD")
if mode=="create":create()
elif mode=="cold":cold()
else:raise ValueError(mode)
