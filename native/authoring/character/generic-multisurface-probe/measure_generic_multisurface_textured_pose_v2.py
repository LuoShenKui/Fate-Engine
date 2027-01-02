"""Independent actual Blender pose from the exact same textured saved source.
No save, new stock export, animation, or production/texture sampling claim.
"""
import bpy,sys,math
from mathutils import Quaternion
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generic_multisurface_handoff_v2 import MiB,canonical,pin,read,fresh,write,private_dir
from generic_multisurface_textured_v2 import SCHEMA,read_plan,neutral_plan,verify_textured
from verify_generic_multisurface_glb import need,strict,sha,MAX_WITNESS
from blender_generic_multisurface_handoff_v2 import startup
from blender_generic_multisurface_textured_v2 import acquire,measured,receipt
from generic_multisurface_export_map import export_map
from generic_multisurface_textured_pose_v2 import read_spec,match_lineage
from measure_generic_multisurface_pose_v2 import observe,compare_neutral,actual_movement

POSE_SCHEMA="fate.artist.generic-multisurface-textured-evaluated-pose.v2"
POSE_RECEIPT="fate.artist.generic-multisurface-textured-evaluated-pose-receipt.v2"
STAGE={"character.glb","source-witness.json","source-map.json","pigment-witness.json","actual-export-map.json","stage-receipt.json"}

def main():
    startup(__file__);a=sys.argv[sys.argv.index("--")+1:]
    need(len(a)==11,"BLEND SHA PLAN SHA STAGE STAGE_SHA COLD COLD_SHA SPEC SPEC_SHA FRESH_OUT")
    blend,bs,plan_path,ps,stage,ss,cold,cs,spec_path,qs,out=a
    blend,plan_path,stage,cold,spec_path,out=map(Path,(blend,plan_path,stage,cold,spec_path,out))
    def inventory():
        private_dir(stage);private_dir(cold)
        need(set(p.name for p in stage.iterdir())==STAGE and set(p.name for p in cold.iterdir())=={"cold-receipt.json"},"exact prior textured stock/cold inventory")
    inventory()
    plan=read_plan(plan_path,ps);spec,sb=read_spec(spec_path,qs,plan)
    need(all(spec[k]==v for k,v in (("source_sha256",bs),("plan_sha256",ps),("stage_receipt_sha256",ss),("cold_receipt_sha256",cs))),"explicit textured pose selected source and prior receipts")
    rb=pin(stage/"stage-receipt.json",ss,MiB);cb=pin(cold/"cold-receipt.json",cs,MiB)
    r=strict(rb,MiB);cr=strict(cb,MiB);need(canonical(r)==rb and canonical(cr)==cb,"exact prior canonical textured stock/cold receipts")
    raw,actual_plan,defaults,(wr,mr,pr,images)=acquire(blend,bs,plan_path,ps)
    need(actual_plan==plan,"actual independent textured saved source plan")
    gb=pin(stage/"character.glb",spec["glb_sha256"],64*MiB)
    proof=verify_textured(gb,wr,pr,images,ps);er=canonical(export_map(gb,wr,mr))
    lineage=match_lineage(spec,{"source_sha256":bs,"plan_sha256":ps,"glb_sha256":sha(gb),"source_witness_sha256":sha(wr),"source_map_sha256":sha(mr),
                               "pigment_witness_sha256":sha(pr),"actual_export_map_sha256":sha(er),"stage_receipt_sha256":ss,"cold_receipt_sha256":cs})
    files={"character.glb":(gb,64*MiB),"source-witness.json":(wr,MAX_WITNESS),"source-map.json":(mr,8*MiB),
           "pigment-witness.json":(pr,MiB),"actual-export-map.json":(er,8*MiB),"stage-receipt.json":(rb,MiB)}
    def check_inputs():
        inventory()
        need(all(read(stage/k,limit)==v for k,(v,limit) in files.items()) and pin(cold/"cold-receipt.json",cs,MiB)==cb
             and pin(blend,bs,256*MiB)==raw and read_plan(plan_path,ps)==plan and read_spec(spec_path,qs,plan)==(spec,sb),"exact immutable actual nine-pin textured closure and pose selection")
    check_inputs()
    need(r==receipt(bs,ps,wr,mr,pr,er,proof),"exact complete prior textured stage receipt")
    expected={"schema":SCHEMA,"stage_receipt_sha256":ss,"source_blend_sha256":bs,"plan_sha256":ps,"source_witness_sha256":sha(wr),"source_map_sha256":sha(mr),
              "pigment_witness_sha256":sha(pr),"actual_export_map_sha256":sha(er),"proof":proof,"exact_cold_review":True,"native_verified":False,"stageable":False,"signed":False,"art_accepted":False}
    need(cr==expected,"exact prior independent textured cold receipt")
    # This projection only supplies the existing generic geometry oracle;
    # the actual source/stock pigment capture and equality are mandatory.
    geometry=neutral_plan(plan);w=strict(wr,MAX_WITNESS);m=strict(mr,8*MiB)
    neutral=observe(geometry,w,m);compare_neutral(w,m,neutral)
    rig=bpy.context.scene.objects[geometry["rig"]["object"]];bone_names={b["id"]:b["bone"] for b in geometry["bones"]};saved={}
    try:
        for rotation in spec["rotations"]:
            name=bone_names[rotation["bone_id"]];q=rig.pose.bones[name];saved[name]=(q.rotation_mode,q.matrix_basis.copy())
            q.rotation_mode="QUATERNION";q.rotation_quaternion=Quaternion(rotation["local_axis"],math.radians(rotation["degrees"]))
        posed=observe(geometry,w,m)
    finally:
        for name,(mode,basis) in saved.items():
            q=rig.pose.bones[name];q.rotation_mode=mode;q.matrix_basis=basis
        bpy.context.view_layer.update()
    need(measured(plan,bs,ps,defaults)==(wr,mr,pr,images),"actual complete neutral geometry/weights/graph/packed PNG source restored")
    restored=observe(geometry,w,m);movement=actual_movement(w,m,spec,neutral,posed,restored)
    check_inputs()
    out=fresh(out,blend,plan_path,stage/"stage-receipt.json",cold/"cold-receipt.json",spec_path)
    lineage["pose_spec_sha256"]=qs
    flags={"actual_blender_evaluated":True,"source_restored":True,"native_verified":False,"stageable":False,"signed":False,"art_accepted":False}
    payload={"schema":POSE_SCHEMA,**lineage,"rotations":spec["rotations"],"required_moving_owners":spec["required_moving_owners"],"require_mixed_positive":spec["require_mixed_positive"],
             "neutral":neutral,"posed":posed,"restored_neutral":restored,"movement":movement,**flags}
    pb=canonical(payload);need(len(pb)<=32*MiB,"bounded actual textured pose evidence");write(out/"evaluated-pose.json",pb)
    need(read(out/"evaluated-pose.json",32*MiB)==pb,"exact emitted actual textured pose witness");check_inputs()
    rec={"schema":POSE_RECEIPT,**lineage,"evaluated_pose_sha256":sha(pb),"movement":movement,"independent_cold_source_witness_exact":True,**flags}
    rb2=canonical(rec);write(out/"evaluated-pose-receipt.json",rb2)
    need(read(out/"evaluated-pose-receipt.json",MiB)==rb2 and read(out/"evaluated-pose.json",32*MiB)==pb,"exact emitted textured pose evidence");check_inputs()
    print("ACTUAL GENERIC MULTISURFACE TEXTURED V2 EVALUATED POSE",sha(pb),canonical(movement).decode().strip(),flush=True)
if __name__=="__main__":main()
