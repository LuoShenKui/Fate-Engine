"""Independent actual Blender cold evaluated local rotation proof for a
previously reviewed v2 neutral multisurface source. No save or new export.
"""
import bpy,sys,math
from pathlib import Path
from mathutils import Quaternion
sys.path.insert(0,str(Path(__file__).resolve().parent))
from generic_multisurface_handoff_v2 import SCHEMA,MiB,canonical,pin,read,fresh,write,private_dir,read_plan
from verify_generic_multisurface_glb import need,strict,sha,MAX_WITNESS
from blender_generic_multisurface_handoff_v2 import startup,open_capture,capture,receipt,stock_verify
from generic_multisurface_export_map import export_map
from generic_multisurface_pose_v2 import read_spec,affected_nodes,EPS,MOVEMENT_MIN
from blender_generic_multisurface_probe import C,rows,xyz

POSE_SCHEMA="fate.artist.generic-multisurface-evaluated-pose.v2"
POSE_RECEIPT="fate.artist.generic-multisurface-evaluated-pose-receipt.v2"
def finite(row):return all(math.isfinite(x) for x in row)

def observe(plan,w,m):
    bpy.context.view_layer.update();deps=bpy.context.evaluated_depsgraph_get();scene=bpy.context.scene
    rig=scene.objects[plan["rig"]["object"]];er=rig.evaluated_get(deps)
    matrices={plan["rig"]["id"]:rows(er.matrix_world)}
    by_bone={b["bone"]:b["id"] for b in plan["bones"]}
    for b in er.pose.bones:matrices[by_bone[b.name]]=rows(C@er.matrix_world@b.matrix)
    positions={};sm={s["id"]:s for s in m["surfaces"]}
    for s in plan["surfaces"]:
        o=scene.objects[s["object"]];ev=o.evaluated_get(deps);matrices[s["node_id"]]=rows(ev.matrix_world)
        mesh=ev.to_mesh(preserve_all_data_layers=True,depsgraph=deps)
        try:
            need(len(mesh.vertices)==len(o.data.vertices)==sm[s["id"]]["raw_vertex_count"] and len(mesh.polygons)==len(o.data.polygons) and len(mesh.loops)==len(o.data.loops)
                 and all(tuple(a.vertices)==tuple(b.vertices) for a,b in zip(mesh.polygons,o.data.polygons,strict=True))
                 and all(a.vertex_index==b.vertex_index for a,b in zip(mesh.loops,o.data.loops,strict=True)),"actual evaluated raw vertex/face/loop identity")
            need(len(mesh.uv_layers)==len(o.data.uv_layers)==1 and all(tuple(a.uv)==tuple(b.uv) for a,b in zip(mesh.uv_layers[0].data,o.data.uv_layers[0].data,strict=True)),"actual evaluated UV topology unchanged")
            pos=[xyz(ev.matrix_world@v.co) for v in mesh.vertices];need(all(finite(v) for v in pos),"finite actual evaluated owner raw positions")
            positions[s["id"]]=pos
        finally:ev.to_mesh_clear()
    need(set(matrices)=={n["id"] for n in w["nodes"]} and all(finite(x) for x in matrices.values()) and set(positions)=={s["id"] for s in w["surfaces"]},"actual complete measured stable node/owner inventory")
    return {"world_by_node":matrices,"positions_by_surface":positions}

def compare_neutral(w,m,neutral):
    for n in w["nodes"]:
        actual=neutral["world_by_node"][n["id"]]
        need(max(abs(a-b) for a,b in zip(actual,n["world"],strict=True))<=2e-5,"actual evaluated neutral world vs source rest")
    maps={s["id"]:s for s in m["surfaces"]}
    for s in w["surfaces"]:
        p=neutral["positions_by_surface"][s["id"]];ids=maps[s["id"]]["seam_vertex_source_ids"]
        need(len(ids)==len(s["vertices"]) and all(math.dist(v["position"],p[j])<=EPS for v,j in zip(s["vertices"],ids,strict=True)),"actual evaluated neutral raw source vs measured witness")

def actual_movement(w,m,spec,neutral,posed,restored):
    d=affected_nodes(w["nodes"],spec["rotations"])
    for state in (posed,restored):
        need(set(state["world_by_node"])==set(neutral["world_by_node"]) and set(state["positions_by_surface"])==set(neutral["positions_by_surface"]),"complete actual pose and restored inventory")
    protected_nodes=set(neutral["world_by_node"])-d
    need(all(neutral["world_by_node"][k]==posed["world_by_node"][k] for k in protected_nodes),"exact protected unrelated actual world matrices")
    world_error=max(abs(x-y) for k,v in neutral["world_by_node"].items() for x,y in zip(v,restored["world_by_node"][k],strict=True))
    position_error=max(math.dist(x,y) for k,v in neutral["positions_by_surface"].items() for x,y in zip(v,restored["positions_by_surface"][k],strict=True))
    need(world_error<=EPS and position_error<=EPS,"actual restored evaluated neutral worlds/raw positions")
    maps={s["id"]:s for s in m["surfaces"]};reports={};mixed=0;protected=0
    for s in w["surfaces"]:
        sid=s["id"];raw=maps[sid];weights={}
        for v,j in zip(s["vertices"],raw["seam_vertex_source_ids"],strict=True):
            need(weights.setdefault(j,v["weights"])==v["weights"],"exact raw source weights across seams")
        count=raw["raw_vertex_count"];need(set(weights)==set(range(count)),"complete raw source weight ownership")
        a=neutral["positions_by_surface"][sid];b=posed["positions_by_surface"][sid]
        need(len(a)==len(b)==count,"actual raw owner pose coverage")
        moved=[math.dist(x,y) for x,y in zip(a,b,strict=True)]
        protected_ids=[j for j in range(count) if not set(weights[j])&d]
        need(all(a[j]==b[j] for j in protected_ids),"exact protected unrelated actual raw vertices")
        protected_set=set(protected_ids);affected_ids=[j for j in range(count) if j not in protected_set]
        positive=sum(moved[j]>MOVEMENT_MIN for j in affected_ids)
        positive_mixed=sum(moved[j]>MOVEMENT_MIN and len(weights[j])>1 for j in affected_ids)
        mixed+=positive_mixed;protected+=len(protected_ids)
        reports[sid]={"raw_vertices":count,"protected_raw_vertices":len(protected_ids),"affected_raw_vertices":len(affected_ids),
                      "positive_raw_vertices":positive,"positive_mixed_raw_vertices":positive_mixed,"max_displacement_m":max(moved)}
    need(protected>0 and len(protected_nodes)>0 and all(reports[k]["positive_raw_vertices"]>0 for k in spec["required_moving_owners"]),"actual required owner movement and protected unrelated support")
    need(not spec["require_mixed_positive"] or mixed>0,"actual required mixed weighted vertex movement")
    return {"protected_world_nodes":len(protected_nodes),"protected_raw_vertices":protected,"positive_mixed_raw_vertices":mixed,
            "restored_neutral_world_max":world_error,"restored_neutral_position_max":position_error,
            "minimum_required_movement_m":MOVEMENT_MIN,"owners":reports}

def main():
    startup(__file__);a=sys.argv[sys.argv.index("--")+1:]
    need(len(a)==11,"BLEND SHA PLAN SHA STAGE STAGE_SHA COLD COLD_SHA SPEC SPEC_SHA FRESH_OUT")
    blend,bs,plan_path,ps,stage,ss,cold,cs,spec_path,qs,out=a
    blend,plan_path,stage,cold,spec_path,out=map(Path,(blend,plan_path,stage,cold,spec_path,out))
    private_dir(stage);private_dir(cold)
    need(set(p.name for p in stage.iterdir())=={"character.glb","source-witness.json","source-map.json","actual-export-map.json","stage-receipt.json"} and set(p.name for p in cold.iterdir())=={"cold-receipt.json"},"exact prior successful stock/cold inventory")
    rb=pin(stage/"stage-receipt.json",ss,MiB);cb=pin(cold/"cold-receipt.json",cs,MiB);r=strict(rb,MiB);cr=strict(cb,MiB)
    need(canonical(r)==rb and canonical(cr)==cb,"exact prior canonical stock/cold receipt")
    plan=read_plan(plan_path,ps);spec,sb=read_spec(spec_path,qs,plan)
    need(all(spec[k]==v for k,v in (("source_sha256",bs),("plan_sha256",ps),("stage_receipt_sha256",ss),("cold_receipt_sha256",cs))),"explicit pose selection exact source/stock/cold lineage")
    raw,actual_plan,w,m,wr,mr=open_capture(blend,bs,plan_path,ps);need(actual_plan==plan,"actual pose source plan unchanged")
    gb=pin(stage/"character.glb",r["proof"]["glb_sha256"],64*MiB);proof=stock_verify(gb,wr);er=canonical(export_map(gb,wr,mr))
    need(pin(stage/"source-witness.json",r["source_witness_sha256"],MAX_WITNESS)==wr and pin(stage/"source-map.json",r["source_map_sha256"],8*MiB)==mr
         and pin(stage/"actual-export-map.json",r["actual_export_map_sha256"],8*MiB)==er,"independent cold exact prior source, seam and export index witnesses")
    need(r==receipt(bs,ps,wr,mr,er,proof),"exact prior actual stock receipt")
    expect={"schema":SCHEMA,"stage_receipt_sha256":ss,"source_blend_sha256":bs,"plan_sha256":ps,"source_witness_sha256":sha(wr),"source_map_sha256":sha(mr),
            "actual_export_map_sha256":sha(er),"proof":proof,"exact_cold_review":True,"native_verified":False,"stageable":False,"signed":False,"art_accepted":False}
    need(cr==expect,"exact prior independent cold receipt")
    neutral=observe(plan,w,m);compare_neutral(w,m,neutral)
    rig=bpy.context.scene.objects[plan["rig"]["object"]];bone_names={b["id"]:b["bone"] for b in plan["bones"]};saved={}
    try:
        for rotation in spec["rotations"]:
            name=bone_names[rotation["bone_id"]];q=rig.pose.bones[name];saved[name]=(q.rotation_mode,q.matrix_basis.copy())
            q.rotation_mode="QUATERNION";q.rotation_quaternion=Quaternion(rotation["local_axis"],math.radians(rotation["degrees"]))
        posed=observe(plan,w,m)
    finally:
        for name,(mode,basis) in saved.items():
            q=rig.pose.bones[name];q.rotation_mode=mode;q.matrix_basis=basis
        bpy.context.view_layer.update()
    need(capture(plan,bs)==(w,m),"exact neutral source capture restored")
    restored=observe(plan,w,m);movement=actual_movement(w,m,spec,neutral,posed,restored)
    def check_inputs():
        private_dir(stage);private_dir(cold)
        need(set(p.name for p in stage.iterdir())=={"character.glb","source-witness.json","source-map.json","actual-export-map.json","stage-receipt.json"} and set(p.name for p in cold.iterdir())=={"cold-receipt.json"},"exact final private stock/cold inventory")
        need(pin(blend,bs,256*MiB)==raw and read_plan(plan_path,ps)==plan and read_spec(spec_path,qs,plan)==(spec,sb)
             and pin(stage/"stage-receipt.json",ss,MiB)==rb and pin(cold/"cold-receipt.json",cs,MiB)==cb and read(stage/"character.glb",64*MiB)==gb
             and read(stage/"source-witness.json",MAX_WITNESS)==wr and read(stage/"source-map.json",8*MiB)==mr and read(stage/"actual-export-map.json",8*MiB)==er,"exact final immutable prior source and full stock/cold closure")
    check_inputs();out=fresh(out,blend,plan_path,stage/"stage-receipt.json",cold/"cold-receipt.json",spec_path)
    lineage={"source_sha256":bs,"plan_sha256":ps,"stage_receipt_sha256":ss,"cold_receipt_sha256":cs,"pose_spec_sha256":qs,
             "glb_sha256":sha(gb),"source_witness_sha256":sha(wr),"source_map_sha256":sha(mr),"actual_export_map_sha256":sha(er)}
    flags={"actual_blender_evaluated":True,"source_restored":True,"native_verified":False,"stageable":False,"signed":False,"art_accepted":False}
    payload={"schema":POSE_SCHEMA,**lineage,"rotations":spec["rotations"],"required_moving_owners":spec["required_moving_owners"],
             "require_mixed_positive":spec["require_mixed_positive"],"neutral":neutral,"posed":posed,"restored_neutral":restored,"movement":movement,**flags}
    pb=canonical(payload);need(len(pb)<=32*MiB,"bounded actual evaluated pose evidence")
    write(out/"evaluated-pose.json",pb)
    need(read(out/"evaluated-pose.json",32*MiB)==pb,"exact emitted actual pose witness");check_inputs()
    rec={"schema":POSE_RECEIPT,**lineage,"evaluated_pose_sha256":sha(pb),"movement":movement,"independent_cold_source_witness_exact":True,**flags}
    recbytes=canonical(rec);write(out/"evaluated-pose-receipt.json",recbytes)
    need(read(out/"evaluated-pose-receipt.json",MiB)==recbytes and read(out/"evaluated-pose.json",32*MiB)==pb,"exact complete emitted pose evidence");check_inputs()
    print("ACTUAL GENERIC MULTISURFACE V2 EVALUATED POSE",sha(pb),canonical(movement).decode().strip(),flush=True)
if __name__=="__main__":main()
