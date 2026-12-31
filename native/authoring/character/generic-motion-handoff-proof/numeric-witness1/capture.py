"""Read-only exact actual1 Blender Action numeric witness, no asset writes."""
import sys
sys.dont_write_bytecode=True
from pathlib import Path
import bpy
args=sys.argv[sys.argv.index("--")+1:]
assert len(args)==4, "MODULE_DIR NEUTRAL_DIR ACTION_DIR NEW_JSON"
modules,neutral,actions,out=map(Path,args)
sys.path.insert(0,str(modules))
import fate_artist_generic_motion_handoff as M
H=M.H
I=M.I
need=H.expect
pins={
 "neutral_blend":"34af655b41f84067d0628b299d4d6550f7df24c35db0ce0a15a33d26f50ca997",
 "neutral_plan":"18d3d78fe0942ba7a66933b74ff4caa16e816d80242d8bb9579279e626f56513",
 "neutral_stage_receipt":"b8ad5f41322554340eac1ffceadb8f4b898a0ff30c423973d46bba4fc2450f2b",
 "neutral_glb":"f503a599050f25f01a827ff226faf3c156471b4c5af94fd2ba3f171d931799f8",
 "motion_module":"e7320c8e4f874f178ddfd5d97292cb250c210923a979d88ffeb9acd09f015f16",
 "rig_module":"f4650073d58490ee12162ac06493d9ce3d8815ef7986d9b8d17fd123253a4ad5",
 "prior_create":"eb0d7b6f07044242025d35b215bb36b14131ca11d6b45c2e94e74a04249b33e2",
 "prior_cold":"c12576fd944960f8a250f913b96fa97711353de9877d99f16f40558c03fc207f"
}
clips={
 "grasp-a":["43cb6b288e1d101c0c2271fc5828fdbb8d28305d064fd0bd65e8d4c22ac175e0","623c6572a568c60b8fed5640ce7195e93b41ae16e6ca4d5f0101b826c4fe7d31","7990c02219ce2c6a1e71e679d4ead40f42163a4893cb73dfb1da5a69820ba849","c99109fb3cc66bc77588de4596ac6228f0472d9f2273de6e56d4de528408750a","5f709f499173b8e241aaaf9ffca935b27b3af2aa7c81292bb917828324d656c6"],
 "tail":["96b20bc190234f3660533eedb08469d11015c9325d439fa518756e51d52e30c0","e8c4918e9423fcaa8f8f75f61033e2f8bbca170e06b012a184fb3a19a73c7660","4135b6c4d40bcbf14e485c911cb55c0f7867ae1f28dd26d20c06bbc988b21e4d","489404c75cc890542e854416d1c49fd63febc13ecef3418183244b1a008cea93","62125cd7fd7135671dd171fb0561eac1c4c5f0fa3866a4cf659088b0bdc42def"],
 "wing-a":["4a2729f9fcb0f7b3e50648b1a1a8092f42e647e74ad030a70b888262a47a8f64","34f17563c8208d3aad56ba15fe97567dae6d32ed52981591331d4e0a3a46832c","6e7bb7fe20a1bd6355fffa4573878cc69f81d29d7131ff1fbaa560ce2160dca0","213de46f6dcf682b7e5fa47a2ec2fcbb2997cbfda57ffde85b569b971bced40f","89b1cea6c8f44c1abc0c23bb8e971cdfb54434ac447297623602d581605219d1"]
}
base=neutral/"Fate-GenericNeutralDeform-Technical.blend"; bp=neutral/"plan.json"; stage=neutral/"staged"
paths={base:pins["neutral_blend"],bp:pins["neutral_plan"],stage/"receipt.json":pins["neutral_stage_receipt"],stage/"character.glb":pins["neutral_glb"],
 Path(M.__file__):pins["motion_module"],Path(H.__file__):pins["rig_module"],
 actions/"actual-motion-test-receipt.json":pins["prior_create"],actions/"actual-cold-receipt.json":pins["prior_cold"]}
for group,hashes in clips.items():
 for f,d in zip(("action.blend","motion-plan.json","unsigned/motion.json","unsigned/receipt.json","cold-receipt.json"),hashes):paths[actions/group/f]=d
def check_all():
 for p,d in paths.items(): H.exact(H.read(p,16*1024*1024),d)
check_all()
need(bpy.app.background and not out.exists(),"Fresh background witness required")
raw=H.read(stage/"character.glb",1024*1024); nodes=H.GLB(raw).doc["nodes"]; parents={child:i for i,n in enumerate(nodes)for child in n.get("children",[])}
plan=H.document(H.read(bp,1024*1024)); bone_names={b["bone"]:b["id"]for b in plan["bone_ids"]}
need(len(nodes)==20 and len(bone_names)==18 and set(n["name"]for n in nodes)==set(bone_names)|{plan["mesh_object"],plan["rig_object"]},"Exact actual node map")
mapping=[{"node_index":i,"name":n["name"],"parent_index":parents.get(i),"semantic_bone_id":bone_names.get(n["name"]),"source_kind":"pose_bone" if n["name"] in bone_names else "object_matrix_world"}for i,n in enumerate(nodes)]
result={"kind":"fate.artist.generic-motion.actual-blender-numeric-witness.v1","pins":pins,"neutral_glb_sha256":pins["neutral_glb"],"neutral_blend_sha256":pins["neutral_blend"],"matrix_representation":"nested four rows in native model basis; multiply column vector; transpose/flatten columns for GLB/Ozz storage","coordinate_transform_rows":H.rows(H.C),"node_mapping":mapping,"actions":{},"art_accepted":False,"runtime_signed":False,"native_runtime_tested":False,"source_files_unchanged":True}
for group,(bs,ps,ms,rs,cs) in clips.items():
 root=actions/group; anim=root/"action.blend"; mp=root/"motion-plan.json"
 rb=H.read(root/"unsigned/receipt.json",1024*1024); prior=H.document(rb)
 # Rerun the canonical independent scalar-FK review and require byte identical receipt + motion.
 bpy.ops.wm.open_mainfile(filepath=str(base),use_scripts=False);bpy.context.view_layer.update()
 motion,receipt=M.review([base,pins["neutral_blend"],bp,pins["neutral_plan"],stage,pins["neutral_stage_receipt"],anim,bs,mp,ps])
 need(H.canonical(receipt)==rb and H.canonical(motion)==H.read(root/"unsigned/motion.json",1024*1024),"Prior exact motion/receipt differs")
 # Fresh independent loaded Action, collect real evaluated Blender matrices, not JSON FK.
 bpy.ops.wm.open_mainfile(filepath=str(anim),use_scripts=False);bpy.context.view_layer.update()
 rig=bpy.data.objects[plan["rig_object"]]; obj=bpy.data.objects[plan["mesh_object"]]; scene=bpy.context.scene
 frames=[]
 for s in prior["actual_pose_samples"]:
  f=s["frame"];scene.frame_set(int(f),subframe=f-int(f));bpy.context.view_layer.update()
  dg=bpy.context.evaluated_depsgraph_get(); er=rig.evaluated_get(dg); eo=obj.evaluated_get(dg)
  need(H.matrix_close(er.matrix_world,I,1e-7)and H.matrix_close(eo.matrix_world,I,1e-7),"Actual object transform changed")
  rows={b.name:H.rows(H.C@er.matrix_world@b.matrix) for b in er.pose.bones}
  need(set(rows)==set(bone_names),"Actual evaluated names differ")
  need(H.digest(rows)==s["actual_native_world_rows_sha256"],"Prior actual pose rows digest differs")
  object_rows={er.name:H.rows(H.C@er.matrix_world@H.C.inverted()),eo.name:H.rows(H.C@eo.matrix_world@H.C.inverted())}
  all_rows=[(rows|object_rows)[n["name"]]for n in nodes]
  frames.append({"frame":f,"seconds":s["seconds"],"actual_native_world_rows":rows,"actual_native_world_rows_sha256":H.digest(rows),"actual_glb_node_world_rows":all_rows,"actual_glb_node_world_rows_sha256":H.digest(all_rows)})
 need(len(frames)==9 and [s["seconds"] for s in frames]==[0,.125,.25,.375,.5,.625,.75,.875,1],"Exact sample clock")
 need(frames[0]["actual_glb_node_world_rows"]==frames[-1]["actual_glb_node_world_rows"],"Actual loop endpoint differs")
 result["actions"][group]={"action_blend_sha256":bs,"motion_plan_sha256":ps,"motion_json_sha256":ms,"receipt_sha256":rs,"cold_receipt_sha256":cs,"exact_canonical_review":True,"samples":frames}
check_all()
H.write_new(out,result)
print("ACTUAL BLENDER NUMERIC WITNESS",len(result["actions"]),sum(len(x["samples"])for x in result["actions"].values()),len(mapping),"ALL PRIOR DIGESTS EXACT")
