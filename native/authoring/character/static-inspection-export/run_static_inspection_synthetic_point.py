"""Actual abstract point fixture runner, explicit source and independent cold."""
import json,stat,sys
from pathlib import Path
from static_inspection_request import canonical,sha,need,exclusive
from static_inspection_face_ownership import derive_ownership,validate_table
from static_inspection_raw_check import raw_check
from run_static_inspection_synthetic import invoke
def inventory(p):return {q.name:sha(q.read_bytes()) for q in p.iterdir()}
def main():
    need(len(sys.argv)==3,"explicit trusted Blender/fresh output")
    b,o=map(Path,sys.argv[1:]);need(b.is_absolute() and b.resolve()==b and b.is_file() and o.is_absolute() and o.resolve()==o and not o.exists(),"canonical binary/fresh output")
    o.mkdir(mode=0o700);need(stat.S_IMODE(o.stat().st_mode)==0o700,"private abstract output")
    h=Path(__file__).resolve().parent;script=h/"static_inspection_synthetic_point_blender.py";n=o/"neutral";c=o/"cold-neutral";a=o/"authored";v=o/"cold-point"
    need(invoke(b,script,["create",n],o/"create.log")==0,"actual neutral create")
    r=json.loads((n/"source-receipt.json").read_bytes());ni=inventory(n)
    need(invoke(b,h/"static_inspection_child.py",[n/"neutral.blend",n/"request.json",c,r["request_sha256"]],o/"cold-neutral.log")==0,"actual neutral cold")
    cr=json.loads((c/"receipt.json").read_bytes());ci=inventory(c)
    pins=[r["source_sha256"],r["request_sha256"],r["plan_sha256"],cr["witness_sha256"],cr["mask_sha256"]]
    need(invoke(b,script,["author",n,c,a,*pins],o/"author.log")==0,"actual authored POINT source")
    ar=json.loads((a/"authored-receipt.json").read_bytes());ai=inventory(a)
    need(invoke(b,script,["verify",n,c,a,v,*pins,ar["authored_source_sha256"],ar["table_sha256"]],o/"cold-point.log")==0,"actual cold POINT verification")
    vr=json.loads((v/"cold-point-receipt.json").read_bytes())
    w=json.loads((c/"measured.json").read_bytes());mask=json.loads((c/"selection.json").read_bytes());raw=(c/"inspection.glb").read_bytes();table=json.loads((a/"ownership.json").read_bytes())
    images={role:(n/(name+".png")).read_bytes() for role,name in (("Skin","AbstractFieldSkinPigment"),("LeftEye","AbstractFieldLeftPigment"),("RightEye","AbstractFieldRightPigment"))}
    derived,receipt=derive_ownership(raw,w,mask,images,table,cr["serializer"]["glb_sha256"],pins[3],pins[4],ar["table_sha256"])
    exclusive(o/"ownership-inspection.glb",derived);actual=(o/"ownership-inspection.glb").read_bytes()
    need(actual==derived and sha(actual)==receipt["derived_glb_sha256"],"actual ownership disk readback")
    values=validate_table(table,w,mask,ar["table_sha256"],pins[3],pins[4])
    proof=raw_check(actual,w,images,skin_ownership=values)
    need(proof==receipt["actual_raw_proof"] and proof["Skin"]["ownership_scalar_exact"] and vr["counts"]["referenced"]==proof["Skin"]["ownership_source_vertices"],"actual independent source scalar and indexed split count")
    split_count=proof["Skin"]["actual_unique_vertices"]-proof["Skin"]["ownership_source_vertices"]
    need(split_count>0,"actual positive Skin indexed seam split count")
    need(inventory(n)==ni and inventory(c)==ci and inventory(a)==ai,"all original/neutral/authored files unchanged")
    exclusive(o/"actual-summary.json",canonical({"neutral":r,"authored":ar,"cold_point":vr,"derived":receipt,"source_inventories_exact":True,"actual_skin_split_vertices":split_count}))
    print("ACTUAL ABSTRACT POINT DERIVATIVE PASS",json.dumps(vr["counts"],sort_keys=True),"actual_skin_split_vertices",split_count)
if __name__=="__main__":main()
