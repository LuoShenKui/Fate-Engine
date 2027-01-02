"""Explicit actual two-process abstract acceptance runner. No artist paths."""
import json,os,stat,subprocess,sys
from pathlib import Path
from static_inspection_request import canonical,sha,need,exclusive
def invoke(blender,script,args,log):
    cmd=[str(blender),"--factory-startup","-b","--disable-autoexec","-t","1","--python-exit-code","2","--python",str(script),"--",*map(str,args)]
    try:
        proc=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=180,env={**os.environ,"PYTHONDONTWRITEBYTECODE":"1","OMP_NUM_THREADS":"1"})
        exclusive(log,proc.stdout);exclusive(log.with_suffix(".exit"),str(proc.returncode).encode()+b"\n")
        return proc.returncode
    except subprocess.TimeoutExpired as e:
        exclusive(log,e.stdout or b"");exclusive(log.with_suffix(".exit"),b"timeout\n");raise
def main():
    need(len(sys.argv)==3,"explicit trusted Blender binary and fresh output")
    blender,out=map(Path,sys.argv[1:]);need(blender.is_absolute() and blender.resolve()==blender and blender.is_file() and out.is_absolute() and out.resolve()==out and not out.exists(),"canonical executable/fresh directory")
    out.mkdir(mode=0o700);need(stat.S_IMODE(out.stat().st_mode)==0o700,"private test output")
    here=Path(__file__).resolve().parent;src=out/"source";raw=out/"cold-output"
    need(invoke(blender,here/"static_inspection_synthetic_blender.py",[src],out/"create.log")==0,"actual abstract create failed")
    r=json.loads((src/"source-receipt.json").read_bytes());s=src/"abstract.blend";q=src/"request.json"
    inventory={p.name:sha(p.read_bytes()) for p in src.iterdir()};need(inventory[s.name]==r["source_sha256"] and inventory[q.name]==r["request_sha256"],"actual source receipt pins")
    need(invoke(blender,here/"static_inspection_child.py",[s,q,raw,r["request_sha256"]],out/"cold.log")==0,"actual cold export failed")
    receipt=json.loads((raw/"receipt.json").read_bytes());need(receipt["source_sha256"]==r["source_sha256"] and receipt["request_sha256"]==r["request_sha256"] and receipt["native_verified"] is False and receipt["stageable"] is False and receipt["art_accepted"] is False,"actual cold receipt")
    need(set(p.name for p in raw.iterdir())=={"selection.json","measured.json","inspection.glb","receipt.json"} and sha((raw/"inspection.glb").read_bytes())==receipt["serializer"]["glb_sha256"] and sha((raw/"measured.json").read_bytes())==receipt["witness_sha256"],"actual emitted exact files")
    # Wrong request pin must fail before creating any output directory.
    wrong=out/"wrong-request"
    need(invoke(blender,here/"static_inspection_child.py",[s,q,wrong,"0"*64],out/"wrong.log")!=0 and not wrong.exists(),"wrong request must refuse before output")
    need({p.name:sha(p.read_bytes()) for p in src.iterdir()}==inventory,"all actual source files unchanged")
    proof=receipt["actual_raw_proof"]
    need(set(proof)=={"Skin","LeftEye","RightEye"} and all(row["indices_exact"] and row["position_normal_uv_exact"] and row["packed_png_exact"] and row["actual_oriented_corners"]>0 for row in proof.values()),"actual independent raw comparison")
    exclusive(out/"actual-summary.json",canonical({"source":r,"cold":receipt,"wrong_pin_refused":True,"source_inventory_unchanged":True}))
    print("ACTUAL ABSTRACT STATIC SOURCE/COLD EXPORT PASS",json.dumps(proof,sort_keys=True))
if __name__=="__main__":main()
