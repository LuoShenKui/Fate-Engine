"""Compare actual new native Ozz body samples to the independently strict V03 dump."""
import hashlib,json,sys
from pathlib import Path
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(v,msg):
    if not v:raise ValueError(msg)
def main(prior,next,out):
    need(not out.exists(),"Fresh actual preservation receipt required")
    a=json.loads(prior.read_text());b=json.loads(next.read_text())
    need(a["schema"]=="fate.native.original-skin-pose-audit.v1" and a["primitive"]=="Fate_BaseBody_v01" and
         b["schema"] in ("fate.native.L04.actual-ozz-hair-contact.v1","fate.native.F02.actual-ozz-hair-contact.v1") and
         a["signed_move_sha256"]==b["move_sha256"] and a["material_sha256"]==b["material_sha256"],
         "Expected matched actual native V03 and L04 Move and material")
    mesh=b["meshes"]["Fate_BaseBody_v01"]
    need(mesh["triangles"]==a["triangles"] and mesh["rest"]==a["rest_positions"],"Actual V03 body neutral geometry changed")
    need(len(a["samples"])==len(b["poses"])==33,"Wrong actual sample cadence")
    total=0
    for x,y in zip(a["samples"],b["poses"]):
        need(x["phase"]==y["phase"] and x["positions"]==y["positions"]["Fate_BaseBody_v01"],"Actual native skinned V03 body pose changed")
        total+=len(x["positions"])
    with out.open("x")as f:json.dump({"scope":"Exact same-phase V03 native body preservation under L04 hair graph composition",
        "prior_native_dump_sha256":sha(prior),"new_native_dump_sha256":sha(next),"move_sha256":b["move_sha256"],
        "old_character_sha256":a["character_sha256"],"new_character_sha256":b["character_sha256"],
        "actual_same_phase_samples":33,"body_vertex_position_samples_exact":total,"native_production_admitted":False},f,indent=2);f.write("\n")
    print(total,"actual prior/new Ozz body vertex sample positions exact")
if __name__=="__main__":main(*[Path(x)for x in sys.argv[1:]])
