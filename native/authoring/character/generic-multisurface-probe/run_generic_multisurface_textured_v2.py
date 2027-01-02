"""Actual future new saved abstract texture-source, stock/cold and refusals."""
import json,sys,stat
from pathlib import Path
from generic_multisurface_handoff_v2 import canonical,write,pin,read,private_dir,MiB
from verify_generic_multisurface_glb import need,sha
from run_generic_multisurface_handoff_v2 import invoke

def main():
    need(len(sys.argv)==4+1,"trusted Blender, prior exact abstract BLEND and PLAN, fresh output")
    b,prior,plan0,o=map(Path,sys.argv[1:]);need(b.is_absolute() and b.resolve()==b and b.is_file() and o.is_absolute() and o.resolve()==o and not o.exists(),"canonical actual paths")
    bs="e81af9f8a848ccafdb8834526ed7003e85e25b1e6b04c8fe78e888f9fafd46e0";ps="fb39879693a3b2d6e22236505ca205d0070cbf2d194ffbf40de4f31caaf16675"
    prior_raw=pin(prior,bs,256*MiB);prior_plan=pin(plan0,ps,MiB)
    o.mkdir(mode=0o700);need(stat.S_IMODE(o.stat().st_mode)==0o700,"private actual root")
    h=Path(__file__).resolve().parent;src=o/"source";stage=o/"stage";cold=o/"cold";tool=h/"blender_generic_multisurface_textured_v2.py"
    need(invoke(b,h/"create_generic_multisurface_textured_v2_fixture.py",[prior,bs,plan0,ps,src],o/"create.log")==0,"actual separate pigment-only saved source")
    def inv(p):
        private_dir(p);return {q.name:sha(read(q,256*MiB)) for q in p.iterdir()}
    si=inv(src);r=json.loads(read(src/"source-receipt.json",MiB));plan=src/"plan.json";s=src/"textured-source.blend"
    need(si[s.name]==r["source_sha256"] and si[plan.name]==r["plan_sha256"],"exact fresh measured source/plan pins")
    args=[s,r["source_sha256"],plan,r["plan_sha256"]]
    need(invoke(b,tool,["stage",*args,stage],o/"stage.log")==0,"actual stock textured byte-identity review; preserve failure")
    st=inv(stage);sr=json.loads(read(stage/"stage-receipt.json",MiB));proof=sr["proof"]
    need(sr["strict_stock_raw_pass"] is True and proof["geometry"]["surfaces"]==4 and len(proof["actual_texture_owners"])==4 and all(sr[k] is False for k in ("stageable","signed","native_verified","art_accepted")),"actual complete four-owner texture and geometry proof")
    need(invoke(b,tool,["cold",*args,stage,st["stage-receipt.json"],cold],o/"cold.log")==0,"actual independent cold textured source")
    cr=json.loads(read(cold/"cold-receipt.json",MiB));need(cr["exact_cold_review"] is True and cr["proof"]==proof and cr["actual_export_map_sha256"]==sr["actual_export_map_sha256"] and cr["pigment_witness_sha256"]==sr["pigment_witness_sha256"],"actual cold exact material/geometry/export identity")
    for name,reason in (("sampler","actual explicit flat/repeat/linear source sampler"),("muted","actual unmuted nodes and valid unmuted links"),("mapped","actual implicit image texture/color mapping equals pristine defaults"),("graph","exact supported three-node opaque graph"),("alpha","exact supported opaque Principled factors/default other lobes"),("unpacked","actual distinct named packed sRGB PNG")):
        p=src/(name+"-source.blend");neg=o/("refused-"+name);log=o/(name+".log");negpin=r[name+"_sha256"]
        need(si[p.name]==negpin and invoke(b,tool,["stage",p,negpin,plan,r["plan_sha256"],neg],log)==2 and reason in read(log,4*MiB).decode("utf-8") and not neg.exists(),"actual expected source refusal "+name)
    neg=o/"refused-stale";log=o/"stale.log"
    need(invoke(b,tool,["stage",s,"0"*64,plan,r["plan_sha256"],neg],log)==2 and "exact independently selected input pin" in read(log,4*MiB).decode("utf-8") and not neg.exists(),"actual stale source refusal")
    need(inv(src)==si and inv(stage)==st and pin(prior,bs,256*MiB)==prior_raw and pin(plan0,ps,MiB)==prior_plan,"actual all fresh and prior sources unchanged")
    write(o/"actual-summary.json",canonical({"stage_receipt_sha256":st["stage-receipt.json"],"cold_receipt_sha256":sha(read(cold/"cold-receipt.json",MiB)),"proof":proof,"all_source_negatives_refused":True,"prior_and_new_sources_unchanged":True,"native_verified":False,"stageable":False,"art_accepted":False}))
    print("ACTUAL LOCAL TEXTURED MULTISURFACE V2 PASS",flush=True)
if __name__=="__main__":main()
