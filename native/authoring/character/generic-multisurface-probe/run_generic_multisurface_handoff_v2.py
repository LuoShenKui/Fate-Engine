"""Separate exact actual v2 local Blender stock/cold review and refusals."""
import json,subprocess,os,sys,stat
from pathlib import Path
from generic_multisurface_handoff_v2 import canonical,write
from verify_generic_multisurface_glb import need,sha

def invoke(b,script,args,log):
    cmd=[str(b),"--factory-startup","-b","--disable-autoexec","-t","1","--python-exit-code","2","--python",str(script),"--",*map(str,args)]
    try:
        p=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,timeout=180,env={**os.environ,"PYTHONDONTWRITEBYTECODE":"1","OMP_NUM_THREADS":"1"})
        write(log,p.stdout);write(log.with_suffix(".exit"),str(p.returncode).encode()+b"\n");return p.returncode
    except subprocess.TimeoutExpired as e:write(log,e.stdout or b"");write(log.with_suffix(".exit"),b"timeout\n");raise

def main():
    need(len(sys.argv)==3,"trusted Blender and fresh actual output")
    b,o=map(Path,sys.argv[1:]);need(b.is_absolute() and b.resolve()==b and b.is_file() and o.is_absolute() and o.resolve()==o and not o.exists(),"canonical actual paths")
    o.mkdir(mode=0o700);need(stat.S_IMODE(o.stat().st_mode)==0o700,"private actual root")
    h=Path(__file__).resolve().parent;src=o/"source";stage=o/"stage";cold=o/"cold";tool=h/"blender_generic_multisurface_handoff_v2.py"
    need(invoke(b,h/"create_generic_multisurface_handoff_v2_fixture.py",[src],o/"create.log")==0,"actual separate saved artist-style abstract source")
    inventory=lambda p:{q.name:sha(q.read_bytes()) for q in p.iterdir()}
    si=inventory(src);r=json.loads((src/"source-receipt.json").read_bytes());plan=src/"plan.json";s=src/"artist-source.blend"
    need(si[s.name]==r["source_sha256"] and si[plan.name]==r["plan_sha256"],"exact source/plan pins")
    args=[s,r["source_sha256"],plan,r["plan_sha256"]]
    need(invoke(b,tool,["stage",*args,stage],o/"stage.log")==0,"actual stock raw v2 review; preserve failure")
    st=inventory(stage);sr=json.loads((stage/"stage-receipt.json").read_bytes())
    need(sr["strict_stock_raw_pass"] is True and sr["proof"]["surfaces"]==4 and all(sr[k] is False for k in ("stageable","signed","native_verified","art_accepted")),"actual exact four-surface raw proof")
    need(invoke(b,tool,["cold",*args,stage,st["stage-receipt.json"],cold],o/"cold.log")==0,"actual independent cold source and stock closure")
    cr=json.loads((cold/"cold-receipt.json").read_bytes());need(cr["exact_cold_review"] is True and cr["proof"]==sr["proof"] and cr["source_map_sha256"]==sr["source_map_sha256"] and cr["actual_export_map_sha256"]==sr["actual_export_map_sha256"],"actual stage/cold exact proof")
    for name,key,reason in (("morph","morph_sha256","ValueError: Unexpected global source datablock: shape_keys"),("foreign-weight","foreign_weight_sha256","actual named group inventory"),("control","control_sha256","no other control or scene")):
        p=src/(name+"-source.blend");neg=o/("refused-"+name);log=o/(name+".log")
        need(si[p.name]==r[key] and invoke(b,tool,["stage",p,r[key],plan,r["plan_sha256"],neg],log)!=0 and reason in log.read_text() and not neg.exists(),"actual expected source refusal "+name)
    neg=o/"refused-stale";log=o/"stale.log"
    need(invoke(b,tool,["stage",s,"0"*64,plan,r["plan_sha256"],neg],log)!=0 and "exact independently selected input pin" in log.read_text() and not neg.exists(),"actual stale source refusal")
    need(inventory(src)==si and inventory(stage)==st,"exact actual source and successful stage unchanged")
    write(o/"actual-summary.json",canonical({"stage_receipt_sha256":st["stage-receipt.json"],"cold_receipt_sha256":sha((cold/"cold-receipt.json").read_bytes()),"proof":sr["proof"],"morph_foreign_control_stale_refused":True,"sources_unchanged":True,"native_verified":False,"stageable":False,"art_accepted":False}))
    print("ACTUAL LOCAL MULTISURFACE HANDOFF V2 PASS",flush=True)
if __name__=="__main__":main()
