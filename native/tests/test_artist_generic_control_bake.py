"""Actual separate Blender control rigs on original generic neutral fixture."""
import bpy,sys,math,copy
from pathlib import Path
from mathutils import Quaternion
source,canonical,mode,base_dir,out=sys.argv[sys.argv.index("--")+1:]
sys.path[:0]=[source,canonical]
import fate_artist_generic_control_bake as B
M=B.M;H=B.H
BASE=Path(base_dir);OUT=Path(out)
BASE_SHA="34af655b41f84067d0628b299d4d6550f7df24c35db0ce0a15a33d26f50ca997"
PLAN_SHA="18d3d78fe0942ba7a66933b74ff4caa16e816d80242d8bb9579279e626f56513"
GLB_SHA="f503a599050f25f01a827ff226faf3c156471b4c5af94fd2ba3f171d931799f8"
RECEIPT_SHA="b8ad5f41322554340eac1ffceadb8f4b898a0ff30c423973d46bba4fc2450f2b"
FR=[1,4,7,10,13]
CLIPS=[
 ("grasp-a",["GraspA","GraspA_End"],[(0,0,1),(1,0,0)],[(0,30,65,-18,0),(0,-20,-45,12,0)]),
 ("tail",["TailPivot","TailLink","TailEnd"],[(0,1,0),(1,0,0),(0,0,1)],[(0,-24,50,-30,0),(0,15,-40,25,0),(0,35,70,-10,0)]),
 ("wing-a",["WingA","WingA_Ray1","WingA_Ray2"],[(1,0,0),(0,0,1),(0,1,0)],[(0,35,80,16,0),(0,-22,-58,15,0),(0,15,44,-15,0)])]
def sha(p):return H.sha(Path(p).read_bytes())
def need(x,msg):assert x,msg
def base_args():return [BASE/"Fate-GenericNeutralDeform-Technical.blend",BASE_SHA,BASE/"plan.json",PLAN_SHA,BASE/"staged",RECEIPT_SHA]
def exact_base():
    need(sha(BASE/"staged/character.glb")==GLB_SHA,"Pinned neutral")
    return M.load_neutral(*base_args())
def source_clip(spec):
    gid,bones,axes,angles=spec;bp,w,raw,proof=exact_base()
    rig=bpy.data.objects[bp["rig_object"]];ctl=bpy.data.objects["TechnicalExcludedControlRig"]
    names=["Control_"+n for n in bones]
    # This new synthetic test source contains real independent editable
    # controls, not a production rig or a purported human-authored animation.
    bpy.ops.object.select_all(action="DESELECT");ctl.select_set(True);bpy.context.view_layer.objects.active=ctl
    bpy.ops.object.mode_set(mode="EDIT")
    for b in list(ctl.data.edit_bones):ctl.data.edit_bones.remove(b)
    for n,cn in zip(bones,names):
        b=ctl.data.edit_bones.new(cn);b.tail=(0,rig.data.bones[n].length,0);b.matrix=rig.data.bones[n].matrix_local;b.length=rig.data.bones[n].length;b.use_deform=False
    bpy.ops.object.mode_set(mode="OBJECT");bpy.context.view_layer.update()
    for n,cn in zip(bones,names):
        c=rig.pose.bones[n].constraints.new("COPY_ROTATION");c.target=ctl;c.subtarget=cn;c.owner_space=c.target_space="LOCAL";c.mix_mode="REPLACE";c.use_x=c.use_y=c.use_z=True
    sc=bpy.context.scene;sc.render.fps=12;sc.render.fps_base=1;sc.frame_start=FR[0];sc.frame_end=FR[-1]
    ac=bpy.data.actions.new("Control_"+gid);ctl.animation_data_create();ctl.animation_data.action=ac
    for n in names:ctl.pose.bones[n].rotation_mode="QUATERNION"
    for j,f in enumerate(FR):
        B.set_frame(f)
        for n,a,s in zip(names,axes,angles):
            b=ctl.pose.bones[n];b.rotation_quaternion=Quaternion(a,math.radians(s[j]));need(b.keyframe_insert(data_path="rotation_quaternion",frame=f,group=n),"Real control key")
    for c in ac.fcurves:
        c.extrapolation="CONSTANT"
        for k in c.keyframe_points:k.interpolation="LINEAR"
    B.set_frame(FR[0])
    folder=OUT/gid;folder.mkdir();p=folder/"control.blend";mp=folder/"control-plan.json"
    doc={"schema":B.SCHEMA,"controller":ctl.name,"pairs":[{"deform":n,"control":cn}for n,cn in zip(bones,names)],"motion":{"schema":M.SCHEMA,"group_id":gid,"track_ids":["b:"+n for n in bones],"action":ac.name,"fps":12,"frames":FR}}
    H.write_new(mp,doc);bpy.context.preferences.filepaths.save_version=0;bpy.ops.wm.save_as_mainfile(filepath=str(p))
    args=base_args()+[p,sha(p),mp,sha(mp)]
    r=B.stage(args,folder/"bake")
    need(len(r["samples"])==9 and r["baked_fk_max_delta"]<=H.EPS_REST and r["baked_skin_max_delta"]<=H.EPS_REST,"Actual complete source and baked equality")
    return {"group":gid,"control_sha256":sha(p),"plan_sha256":sha(mp),"bake_receipt_sha256":sha(folder/"bake/receipt.json"),"unsigned_motion_sha256":r["unsigned_motion_json_sha256"],"maxima":{k:r[k]for k in ("source_fk_max_delta","source_skin_max_delta","baked_fk_max_delta","baked_skin_max_delta")}}
def create():
    OUT.mkdir(exist_ok=False);results=[source_clip(s)for s in CLIPS];bp,w,raw,proof=exact_base()
    folder=OUT/"grasp-a";doc=H.document((folder/"control-plan.json").read_bytes());neg=[]
    def reset():
        bpy.ops.wm.open_mainfile(filepath=str(folder/"control.blend"),use_scripts=False);bpy.context.view_layer.update()
        r=bpy.data.objects[bp["rig_object"]];c=bpy.data.objects[doc["controller"]];return r,c,r.pose.bones["GraspA"].constraints[0],c.animation_data.action
    def reject(fn,label):
        try:fn()
        except (ValueError,RuntimeError,TypeError,KeyError,IndexError) as e:neg.append({"case":label,"reason":str(e)});return
        raise AssertionError("Actual unexpected pass: "+label)
    def run(f,label,d=doc):
        r,c,con,ac=reset();f(r,c,con,ac);bpy.context.view_layer.update()
        reject(lambda:B.source_loaded(bp,w,raw,proof,d),label)
    d=copy.deepcopy(doc);d["controller"]="NotExcluded";run(lambda *a:None,"unlisted controller",d)
    d=copy.deepcopy(doc);d["pairs"][1]["control"]=d["pairs"][0]["control"];run(lambda *a:None,"duplicate control ownership",d)
    run(lambda r,c,k,a:setattr(k,"subtarget","missing"),"missing actual target bone")
    run(lambda r,c,k,a:setattr(k,"target_space","WORLD"),"world target space")
    run(lambda r,c,k,a:setattr(k,"owner_space","WORLD"),"world owner space")
    run(lambda r,c,k,a:setattr(k,"mix_mode","ADD"),"nonreplace rotation")
    run(lambda r,c,k,a:setattr(k,"use_y",False),"partial axis")
    run(lambda r,c,k,a:setattr(k,"invert_x",True),"inverted axis")
    run(lambda r,c,k,a:setattr(k,"influence",.5),"partial influence")
    run(lambda r,c,k,a:setattr(k,"mute",True),"muted constraint")
    run(lambda r,c,k,a:r.pose.bones["GraspA"].constraints.new("COPY_LOCATION"),"extra actual deform constraint")
    run(lambda r,c,k,a:r.pose.bones["TailPivot"].constraints.new("COPY_ROTATION"),"outside semantic branch constraint")
    run(lambda r,c,k,a:c.pose.bones["Control_GraspA"].constraints.new("COPY_ROTATION"),"hidden control constraint")
    run(lambda r,c,k,a:c.pose.bones["Control_GraspA"].driver_add("location",0),"control driver")
    run(lambda r,c,k,a:c.animation_data.nla_tracks.new(),"control NLA")
    run(lambda r,c,k,a:c.pose.bones["Control_GraspA"].keyframe_insert(data_path="location",frame=1),"constant T curve")
    run(lambda r,c,k,a:c.pose.bones["Control_GraspA"].keyframe_insert(data_path="scale",frame=1),"constant S curve")
    run(lambda r,c,k,a:a.fcurves[0].keyframe_points[1].__setattr__("interpolation","BEZIER"),"nonlinear curve")
    run(lambda r,c,k,a:a.fcurves[0].keyframe_points[1].co.__setattr__("x",4.5),"fractional clock")
    run(lambda r,c,k,a:setattr(c.pose.bones["Control_GraspA"].bone,"use_deform",True),"deforming control")
    def morph(*_):bpy.data.objects[bp["mesh_object"]].data.shape_keys.key_blocks["TailAccent"].data[0].co.x+=.01
    run(morph,"changed neutral morph")
    def weight(*_):
        o=bpy.data.objects[bp["mesh_object"]]
        for g in list(o.data.vertices[0].groups):o.vertex_groups[g.group].remove([0])
        o.vertex_groups["WingB"].add([0],1,"REPLACE")
    run(weight,"changed neutral weight")
    def loop(r,c,k,a):
        path=c.pose.bones["Control_GraspA"].path_from_id("rotation_quaternion")
        for f in a.fcurves:
            if f.data_path==path:f.keyframe_points[-1].co.y=f.keyframe_points[2].co.y
    run(loop,"changed repeated loop terminal")
    reject(lambda:B.inputs(base_args()+[folder/"control.blend",sha(folder/"control.blend"),folder/"control-plan.json","0"*64]),"stale control plan")
    reject(lambda:B.inputs(base_args()+[folder/"control.blend","0"*64,folder/"control-plan.json",sha(folder/"control-plan.json")]),"stale control source")
    H.write_new(OUT/"actual-control-test.json",{"clips":results,"actual_negatives":neg,"neutral_source_unchanged":sha(base_args()[0])==BASE_SHA,"runtime_signed":False,"art_accepted":False})
    print("ACTUAL CONTROL BAKE",len(results),27,len(neg))
def cold():
    d=H.document((OUT/"actual-control-test.json").read_bytes());a=[]
    for r in d["clips"]:
        f=OUT/r["group"];B.cold(base_args()+[f/"control.blend",r["control_sha256"],f/"control-plan.json",r["plan_sha256"]],f/"bake",r["bake_receipt_sha256"],f/"cold.json");a.append(r["group"])
    H.write_new(OUT/"actual-cold.json",{"exact_cold_clips":a,"runtime_signed":False,"art_accepted":False});print("ACTUAL CONTROL COLD",len(a))
if mode=="create":create()
elif mode=="cold":cold()
else:raise ValueError(mode)
