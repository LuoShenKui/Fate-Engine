"""Use existing actual fixture creator and exact stock/cold handoff."""
import sys,json,stat
from pathlib import Path
from run_generic_multisurface_handoff_v2 import invoke
from generic_multisurface_handoff_v2 import canonical,write,read,private_dir,MiB,MAX_PLAN
from verify_generic_multisurface_glb import need,sha,MAX_WITNESS

SOURCE={**{name:256*MiB for name in ("artist-source.blend","morph-source.blend","foreign-weight-source.blend","control-source.blend")},
        "plan.json":MAX_PLAN,"source-receipt.json":MiB}
DRAFT={"plan.json":MAX_PLAN,"draft-receipt.json":MAX_PLAN}
REVIEW={"saved-plan-review.json":MiB}
STAGE={"source-witness.json":MAX_WITNESS,"source-map.json":8*MiB,"actual-export-map.json":8*MiB,
       "character.glb":64*MiB,"stage-receipt.json":MiB}
COLD={"cold-receipt.json":MiB}

def inventory(path,limits):
    private_dir(path)
    need({q.name for q in path.iterdir()}==set(limits),"Exact owned actual inventory: "+path.name)
    return {name:sha(read(path/name,limit)) for name,limit in limits.items()}

def main():
    need(len(sys.argv)==3,"Trusted Blender and fresh actual output root")
    b,o=map(Path,sys.argv[1:])
    need(b.is_absolute() and b.resolve(strict=True)==b and b.is_file() and o.is_absolute() and o.resolve()==o and not o.exists(),
         "Canonical actual paths")
    o.mkdir(mode=0o700);need(stat.S_IMODE(o.stat().st_mode)==0o700,"Private actual root")
    h=Path(__file__).resolve().parent;s=o/"source";d=o/"draft";v=o/"review";st=o/"stage";cold=o/"cold"
    retained={};logs={}
    def remember(path,limits):
        row=inventory(path,limits);retained[path]=(limits,row);return row
    def run(script,args,tag):
        log=o/(tag+".log");status=log.with_suffix(".exit")
        try:
            return invoke(b,h/script,args,log)
        finally:
            # Preserve exact actual logs even for a failed process or timeout.
            # No deletion/retry. A missing log on launch failure stays missing.
            for p,limit in ((log,16*MiB),(status,256)):
                if p.exists() or p.is_symlink():logs[p]=(limit,sha(read(p,limit)))
    def doc(path,limit=MiB):return json.loads(read(path,limit))
    def unchanged():
        private_dir(o)
        for path,(limits,row) in retained.items():
            need(inventory(path,limits)==row,"Retained actual inventory changed: "+path.name)
        for path,(limit,digest) in logs.items():
            need(sha(read(path,limit))==digest,"Retained actual log changed: "+path.name)
    try:
        need(run("create_generic_multisurface_handoff_v2_fixture.py",[s],"create")==0,"Existing actual source fixture")
        original=remember(s,SOURCE);r=doc(s/"source-receipt.json")
        blend=s/"artist-source.blend";expected=s/"plan.json";bs=r["source_sha256"];ps=r["plan_sha256"]
        need(original[blend.name]==bs and original[expected.name]==ps,"Independent exact fixture input pins")
        test="test_blender_generic_rig_plan_draft.py";tool="blender_generic_rig_plan_draft.py"
        need(run(test,["positive",blend,bs,expected,ps,d],"operator")==0,"Actual selection operator plan authoring")
        di=remember(d,DRAFT);dr=doc(d/"draft-receipt.json",MAX_PLAN)
        need(di["plan.json"]==ps and dr["saved_source_verified"] is False,"Exact same plan, live-only draft")
        args=["verify-saved",blend,bs,d,di["draft-receipt.json"]]
        need(run(tool,[*args,v],"verify-saved")==0,"Separate actual saved-source recapture")
        vi=remember(v,REVIEW);vr=doc(v/"saved-plan-review.json")
        need(vr["saved_source_verified"] is True and vr["witness_sha256"]==dr["live_witness_sha256"] and
             vr["source_map_sha256"]==dr["live_source_map_sha256"],"Exact independently recaptured saved source")
        need(run(tool,["verify-saved",blend,"0"*64,d,di["draft-receipt.json"],o/"stale"],"stale")==2 and
             read(o/"stale.exit",256)==b"2\n" and b"Exact unapproved draft receipt" in read(o/"stale.log",16*MiB) and
             not (o/"stale").exists() and not (o/"stale").is_symlink(),"Actual stale source refusal with configured exit2")
        foreign=s/"foreign-weight-source.blend"
        need(original[foreign.name]==r["foreign_weight_sha256"] and
             run(test,["foreign",foreign,r["foreign_weight_sha256"],expected,ps,o/"foreign-draft"],"foreign")==0 and
             not (o/"foreign-draft").exists() and not (o/"foreign-draft").is_symlink(),"Actual foreign weight domain refusal")
        handoff="blender_generic_multisurface_handoff_v2.py";stage_args=[blend,bs,d/"plan.json",ps]
        need(run(handoff,["stage",*stage_args,st],"stage")==0,"Existing exact stock export from artist-selected plan")
        si=remember(st,STAGE);sr=doc(st/"stage-receipt.json")
        need(sr["strict_stock_raw_pass"] is True and sr["proof"]["surfaces"]==4 and
             sr["source_witness_sha256"]==dr["live_witness_sha256"] and sr["source_map_sha256"]==dr["live_source_map_sha256"],
             "Actual existing stage uses identical live and independently saved source witness")
        need(run(handoff,["cold",*stage_args,st,si["stage-receipt.json"],cold],"cold")==0,"Existing actual independent export cold")
        ci=remember(cold,COLD);cr=doc(cold/"cold-receipt.json")
        need(cr["exact_cold_review"] is True and cr["proof"]==sr["proof"],"Exact actual cold stock proof")
        unchanged()
        write(o/"summary.json",canonical({"actual_selection_plan_sha256":ps,"draft_receipt_sha256":di["draft-receipt.json"],
            "saved_review_sha256":vi["saved-plan-review.json"],"stage_receipt_sha256":si["stage-receipt.json"],"cold_receipt_sha256":ci["cold-receipt.json"],
            "wrong_owner_incomplete_foreign_stale_refused":True,"actual_source_unchanged":True,
            "native_verified":False,"signed":False,"stageable":False,"art_accepted":False}))
        print("ACTUAL GENERIC PLAN DRAFT SELECTION / STOCK / COLD PASS")
    finally:
        unchanged()
if __name__=="__main__":main()
