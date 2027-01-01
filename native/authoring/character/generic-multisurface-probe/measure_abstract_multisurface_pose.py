"""Pinned abstract Blender source neutral/pose witness for native indexed skin.
No source save, render, new export, native execution or production admission.
"""
import math
from pathlib import Path
import sys
import bpy
from mathutils import Quaternion, Matrix
sys.path.insert(0,str(Path(__file__).resolve().parent))
from blender_generic_multisurface_probe import (RIG,BONES,SURFACES,C,actual_open,capture,rows,xyz,
    need,pin,fresh,write,json_bytes,file_sha,sha)
from verify_generic_multisurface_glb import verify,strict

# Exact independently verified actual3/cold-repeat abstract inputs only.
SOURCE="d547a6fe0b04b68ac35d002756762eabc7f0a259f33ece684f037bb1b747d03b"
STOCK="536282955b5a158d09b3f31e0f4aa919667e507f3abb26cc0c4c663e678cab9f"
WITNESS="1ea1ca6da9d2b1ebfed27dba62778d80c00ffc41e41a6abf2d6279237a40004c"
FAILURE="af53d1baf295f481491751999fb44b08160f498f69808d7c6c0f49ded9b57a66"
DERIVATIVE="0ac8a1d23a568a0c5ed00428971ba62d542b20051aa3891997677003d47a760b"
PREFLIGHT="a5faab71da0d0df01c373ebeec0710d8be8ff5dc9588e57814d9f9cbc440ce67"
RECEIPT="884c4f514d5db872ad9fb1608dd551dc60897680d4260873b1e5ac255ccb929f"
EPS=2e-6
def folder(path,names):
    p=Path(path);need(p.is_absolute() and p.resolve(strict=True)==p and p.is_dir() and {q.name for q in p.iterdir()}==set(names),"Exact pinned input directory inventory")
    return p
def finite(v):return all(math.isfinite(x) for x in v)
def observe(scene,w):
    bpy.context.view_layer.update()
    deps=bpy.context.evaluated_depsgraph_get()
    rig=scene.objects[RIG];er=rig.evaluated_get(deps)
    matrices={RIG:rows(er.matrix_world)}
    for b in er.pose.bones:matrices[b.name]=rows(C@er.matrix_world@b.matrix)
    positions={}
    for name in SURFACES:
        o=scene.objects[name];ev=o.evaluated_get(deps);matrices[name]=rows(ev.matrix_world)
        m=ev.to_mesh(preserve_all_data_layers=False,depsgraph=deps)
        try:
            need(len(m.vertices)==3 and len(m.polygons)==1 and tuple(m.polygons[0].vertices)==(0,1,2),"Evaluated abstract topology changed")
            positions[name]=[xyz(ev.matrix_world@v.co) for v in m.vertices]
            need(all(finite(v) for v in positions[name]),"Nonfinite actual evaluated position")
        finally:ev.to_mesh_clear()
    need(set(matrices)=={n["node"] for n in w["nodes"]} and all(finite(row) for row in matrices.values()),"Exact actual measured named pose inventory")
    return {"world_by_node":matrices,"positions_by_surface":positions}
def distance(a,b):return math.dist(a,b)
def check_inputs(paths):
    for p,h in paths:need(file_sha(p)==h,"Pinned source/stock/witness/derivative receipt changed")
def main(a):
    need(len(a)==4,"ORIGINAL_SOURCE_BLEND REPEATED_STOCK_DIR REPEATED_DERIVED_DIR FRESH_OUTPUT_DIR")
    src=pin(a[0],SOURCE)
    stage=folder(a[1],("source-witness.json","abstract-export.glb","strict-raw-failure.json"))
    der=folder(a[2],("abstract-normalized-derivative.glb","structural-preflight.json","strict-derivative-receipt.json"))
    stock=pin(stage/"abstract-export.glb",STOCK);wp=pin(stage/"source-witness.json",WITNESS);fp=pin(stage/"strict-raw-failure.json",FAILURE)
    glb=pin(der/"abstract-normalized-derivative.glb",DERIVATIVE);pp=pin(der/"structural-preflight.json",PREFLIGHT);rp=pin(der/"strict-derivative-receipt.json",RECEIPT)
    paths=((src,SOURCE),(stock,STOCK),(wp,WITNESS),(fp,FAILURE),(glb,DERIVATIVE),(pp,PREFLIGHT),(rp,RECEIPT))
    wr=wp.read_bytes();raw=stock.read_bytes();derived=glb.read_bytes()
    failure=strict(fp.read_bytes(),1024*1024);preflight=strict(pp.read_bytes(),1024*1024);receipt=strict(rp.read_bytes(),1024*1024)
    need(failure["strict_raw_pass"] is False and failure["error"]=="Actual exact node inventory" and failure["source_sha256"]==SOURCE and failure["glb_sha256"]==STOCK and failure["witness_sha256"]==WITNESS,"Exact original stock failure required")
    try:verify(raw,wr,STOCK,WITNESS)
    except ValueError as exc:need(str(exc)=="Actual exact node inventory","Original stock strict error differs")
    else:raise ValueError("Original stock strict failure absent")
    proof=verify(derived,wr,DERIVATIVE,WITNESS)
    need(receipt["preflight"]==preflight and receipt["proof"]==proof and receipt["strict_derivative_pass"] is True and
        all(receipt[k] is False for k in ("cold_source_verified","native_verified","signed","production_admitted","art_accepted")),
        "Exact prior raw-only derivative receipt")
    actual_open(src);scene=bpy.context.scene;w=capture(scene,SOURCE)
    need(json_bytes(w)==wr,"Independent exact cold measured neutral witness differs")
    neutral=observe(scene,w)
    source_names={n["id"]:n["node"] for n in w["nodes"]}
    for s in w["surfaces"]:
        measured=neutral["positions_by_surface"][source_names[s["node"]]]
        need(all(distance(v["position"],p)<=EPS for v,p in zip(s["vertices"],measured)),"Actual evaluated neutral differs from raw source")
    rig=scene.objects[RIG];saved={}
    # Explicit original abstract two joint key pose, not a human motion.
    rotations=((BONES[2],30.),(BONES[3],-45.))
    try:
        for n,angle in rotations:
            q=rig.pose.bones[n];saved[n]=(q.rotation_mode,q.matrix_basis.copy())
            q.rotation_mode="QUATERNION";q.rotation_quaternion=Quaternion((0,0,1),math.radians(angle))
        posed=observe(scene,w)
    finally:
        for n,(mode,basis) in saved.items():
            q=rig.pose.bones[n];q.rotation_mode=mode;q.matrix_basis=basis
        bpy.context.view_layer.update()
    need(capture(scene,SOURCE)==w,"In-memory neutral source failed exact restoration")
    # Re-evaluate the actual restored rig/mesh; static authoring capture
    # alone does not prove depsgraph/pose evaluation was restored.
    restored=observe(scene,w)
    need(set(restored["world_by_node"])==set(neutral["world_by_node"]) and
         set(restored["positions_by_surface"])==set(neutral["positions_by_surface"]),"Actual restored evaluated owner inventory differs")
    world_error=max(abs(x-y) for n,v in neutral["world_by_node"].items() for x,y in zip(v,restored["world_by_node"][n]))
    position_error=max(distance(x,y) for n,v in neutral["positions_by_surface"].items() for x,y in zip(v,restored["positions_by_surface"][n]))
    need(world_error<=EPS and position_error<=EPS,"Actual restored evaluated neutral worlds/mesh differ")
    before=neutral["positions_by_surface"];after=posed["positions_by_surface"]
    moves={n:[distance(x,y) for x,y in zip(before[n],after[n])] for n in SURFACES}
    need(moves[SURFACES[0]][1]>.02 and max(moves[SURFACES[1]])>.05 and max(moves[SURFACES[2]])<=EPS and
         moves[SURFACES[0]][0]<=EPS and moves[SURFACES[0]][2]<=EPS,"Actual abstract mixed-body/left-only displacement or protected vertices failed")
    check_inputs(paths)
    payload={"schema":"fate.abstract-multisurface-blender-evaluated-pose.v1","source_sha256":SOURCE,"stock_sha256":STOCK,
        "source_witness_sha256":WITNESS,"derivative_sha256":DERIVATIVE,
        "rotations":[{"node":n,"local_axis":[0,0,1],"degrees":angle} for n,angle in rotations],
        "neutral":neutral,"posed":posed,"restored_neutral":restored,"restored_neutral_world_max":world_error,"restored_neutral_position_max":position_error,
        "source_restored":True,"actual_blender_evaluated":True,
        "native_verified":False,"signed":False,"production_admitted":False,"art_accepted":False}
    pb=json_bytes(payload);out=fresh(a[3]);write(out/"source-witness.json",wr);write(out/"abstract-normalized-derivative.glb",derived)
    write(out/"evaluated-pose.json",pb)
    check_inputs(paths)
    write(out/"evaluated-pose-receipt.json",json_bytes({"schema":"fate.abstract-multisurface-evaluated-pose-receipt.v1",
        "source_sha256":SOURCE,"stock_sha256":STOCK,"stock_original_strict_pass":False,"source_witness_sha256":WITNESS,
        "strict_derivative_receipt_sha256":RECEIPT,"derivative_sha256":DERIVATIVE,"evaluated_pose_sha256":sha(pb),
        "independent_cold_source_witness_exact":True,"actual_blender_evaluated":True,"source_restored":True,
        "restored_neutral_world_max":world_error,"restored_neutral_position_max":position_error,
        "native_verified":False,"signed":False,"production_admitted":False,"art_accepted":False}))
    print("ACTUAL ABSTRACT BLENDER EVALUATED NEUTRAL/POSE PASS",sha(pb),json_bytes(moves).decode().strip())

if __name__=="__main__":
    need(bpy.app.background and not bpy.data.filepath and not bpy.context.preferences.filepaths.use_scripts_auto_execute and sys.argv.count("--")==1,"Fresh background CLI only")
    f=sys.argv[1:sys.argv.index("--")]
    need(f[:-1]==["--factory-startup","-b","--disable-autoexec","-t","1","--python-exit-code","2","--python"] and Path(f[-1]).resolve(strict=True)==Path(__file__).resolve(strict=True),"Exact isolated startup only")
    main(sys.argv[sys.argv.index("--")+1:])
