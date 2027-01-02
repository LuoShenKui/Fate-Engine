"""Actual separate synthetic author/prepare/cold relative-key review proof."""
import sys,stat,json
from pathlib import Path
from static_inspection_request import canonical,sha,need,exclusive
from run_static_inspection_synthetic import invoke

def inventory(d):return {p.name:sha(p.read_bytes()) for p in d.iterdir()}

def main():
    need(len(sys.argv)==3,"trusted Blender binary and fresh fixture root")
    b,o=map(Path,sys.argv[1:]);need(b.is_absolute() and b.resolve()==b and b.is_file() and o.is_absolute() and o.resolve()==o and not o.exists(),"canonical fixture inputs")
    o.mkdir(mode=0o700);need(stat.S_IMODE(o.stat().st_mode)==0o700,"private fixture root")
    h=Path(__file__).resolve().parent;src=o/"source";prepare=h/"static_inspection_sculpt_prepare.py";child=h/"static_inspection_sculpt_child.py"
    need(invoke(b,h/"static_inspection_synthetic_sculpt_blender.py",[src],o/"create.log")==0,"actual synthetic source creation")
    old=inventory(src);need("old static v1 shape refusal: static local mesh only" in (o/"create.log").read_text(),"actual legacy no-shape gate still refuses")
    def prepare_run(name,source=None,spec=None,ok=True,reason=None):
        source=source or name;spec=spec or name;out=o/(name+"-prepare");log=o/(name+"-prepare.log");q=src/(spec+".json")
        rc=invoke(b,prepare,[src/(source+".blend"),q,out,old[q.name]],log)
        if ok:
            need(rc==0 and set(inventory(out))=={"sculpt-request.json"},"actual measured relative-key request")
            return out/"sculpt-request.json"
        need(rc!=0 and reason in log.read_text() and (not out.exists() or not (out/"sculpt-request.json").exists()),"actual explicit prepare refusal: "+name)
    def child_run(name,q,ok=True,reason=None):
        out=o/(name+"-capture");log=o/(name+"-capture.log")
        rc=invoke(b,child,[src/(name+".blend"),q,out,sha(q.read_bytes())],log)
        if ok:
            need(rc==0 and set(inventory(out))=={"selection.json","measured.json","inspection.glb","sculpt-snapshot-receipt.json"},"actual measured static snapshot")
            r=json.loads((out/"sculpt-snapshot-receipt.json").read_bytes());p=r["actual_geometry_protection"]
            need(r["source_sha256"]==old[name+".blend"] and r["request_sha256"]==sha(q.read_bytes()) and r["serializer"]["glb_sha256"]==sha((out/"inspection.glb").read_bytes()) and r["witness_sha256"]==sha((out/"measured.json").read_bytes()) and r["mask_sha256"]==sha((out/"selection.json").read_bytes()),"exact actual disk receipt links")
            need(p["changed_skin_vertices"]>0 and p["protected_skin_vertices"]>0 and p["protected_skin_corners"]>0 and p["actual_eye_geometry_exact"] and p["new_bvh_candidate_identities"]==0 and r["source_unchanged"] and all(r[k] is False for k in ("native_verified","stageable","art_accepted")) and r["unsigned"] is True,"actual strict geometry/protection gates")
            return r
        need(rc!=0 and reason in log.read_text() and (not out.exists() or not (out/"sculpt-snapshot-receipt.json").exists()),"actual explicit capture refusal: "+name)
    q=prepare_run("positive");receipt=child_run("positive",q)
    prepare_run("wrong-weight",source="positive",ok=False,reason="exact saved named key")
    prepare_run("raw-protected",ok=False,reason="raw protected complement")
    prepare_run("extra-key",ok=False,reason="exact local simple relative-key stack")
    # Repin valid canonical request bytes but deliberately wrong key-coordinate
    # hash, isolating actual semantic check from outer request hash.
    altered=json.loads(q.read_bytes());altered["relative_key"]["coordinates_sha256"]="0"*64
    need(altered!=json.loads(q.read_bytes()),"distinct deliberate coordinate hash")
    wronginput=o/"wrong-coordinate-input";wronginput.mkdir(mode=0o700)
    need(stat.S_IMODE(wronginput.stat().st_mode)==0o700,"private wrong-coordinate input sibling")
    wrongq=wronginput/"request.json";badbytes=canonical(altered);exclusive(wrongq,badbytes)
    badcoord=o/"wrong-coordinate"
    need(invoke(b,child,[src/"positive.blend",wrongq,badcoord,sha(badbytes)],o/"wrong-coordinate.log")!=0 and not (badcoord/"sculpt-snapshot-receipt.json").exists() and "actual authored relative-key coordinate pin" in (o/"wrong-coordinate.log").read_text(),"actual repinned wrong coordinate hash refusal")
    q2=prepare_run("near-boundary")
    child_run("near-boundary",q2,ok=False,reason="protected evaluated vertex positions/corner normals exact")
    bad=o/"wrong-pin";need(invoke(b,child,[src/"positive.blend",q,bad,"0"*64],o/"wrong-pin.log")!=0 and not bad.exists() and "exact sculpt request pin" in (o/"wrong-pin.log").read_text(),"wrong request pin before output")
    need(inventory(src)==old,"all actual saved synthetic sources/specs/pigments unchanged")
    exclusive(o/"actual-summary.json",canonical({"positive":receipt,"wrong_weight_refused":True,"raw_protected_refused":True,"extra_key_refused":True,"evaluated_protection_refused":True,"wrong_request_pin_refused":True,"wrong_key_coordinate_pin_refused":True,"old_v1_refused":True,"all_sources_unchanged":True}))
    print("ACTUAL ABSTRACT RELATIVE KEY SNAPSHOT PASS",json.dumps(receipt["actual_geometry_protection"],sort_keys=True))
if __name__=="__main__":main()
