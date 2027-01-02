"""Actual separate controlled saved Blender mip128 pigment closure only."""
import json,sys,stat
from pathlib import Path
from generic_multisurface_handoff_v2 import canonical,write,pin,read,private_dir,MiB,fresh
from verify_generic_multisurface_glb import need,sha,strict,MAX_WITNESS
from generic_multisurface_textured_v2 import verify_textured,rgb_png
from generic_multisurface_mip128_fixture import SCHEMA,SIDE,png128,compare_stock
from run_generic_multisurface_handoff_v2 import invoke

# Explicitly exact earlier actual source (four RGB8 4x4 pigments) not a
# user-selected arbitrary file tree. No old source or pigment is replaced.
OLD={
 "source/textured-source.blend":("981b8b7313783f0edd3808a289897362c0dbc09e8999de0a317f99335895ce02",256*MiB),
 "source/plan.json":("03e7182f82b8153b1dea2e338e075c6d1eb3055f3b7c51f3e879d220daaed637",MiB),
 "stage/character.glb":("98012aa94ee9ded70e487b0a0a21ee463be95a1f94f83aaa25f95ec1948f04f6",64*MiB),
 "stage/source-witness.json":("d7d2d378ff51b7c8cfec48207fe4fb69b16509e867ba3402b5695b22251f1f43",MAX_WITNESS),
 "stage/source-map.json":("d1c3ae9460634963885b80b0a49bb34f0f9861d41f268681e704e397b2fc49a1",8*MiB),
 "stage/pigment-witness.json":("53fa9722b9116d4610bebb7cfa8549da41291ad8ecac024fddd7ae352ac3e679",MiB),
 "stage/actual-export-map.json":("623f07cdaa86789c0dce91e7b52fd1945d4156e9cd4fe500597977314a9b2196",8*MiB),
 "stage/stage-receipt.json":("9292e4f36b12bdbeb4f737ed21f0ad916b15f8e1715edf4715c6b78281144d27",MiB),
 "cold/cold-receipt.json":("585d934fa2cda3042c85286e51230e8d00ed00bc88fa16d251a9079409c22f63",MiB)}
BS="e81af9f8a848ccafdb8834526ed7003e85e25b1e6b04c8fe78e888f9fafd46e0";PS="fb39879693a3b2d6e22236505ca205d0070cbf2d194ffbf40de4f31caaf16675"
def inv(p):
    private_dir(p);return {q.name:sha(read(q,256*MiB)) for q in p.iterdir()}
def without(raw,limit,keys):
    d=strict(raw,limit)
    for k in keys:del d[k]
    return d
def main():
    need(len(sys.argv)==6,"trusted Blender, exact prior neutral BLEND and PLAN, exact prior textured root, fresh output")
    b,neutral,oldplan,old,o=map(Path,sys.argv[1:])
    need(b.is_absolute() and b.resolve()==b and b.is_file() and old.is_absolute() and old.resolve()==old,"canonical explicit fixture inputs")
    prior=pin(neutral,BS,256*MiB);np=pin(oldplan,PS,MiB)
    for directory in (old,old/"source",old/"stage",old/"cold"):private_dir(directory)
    original={f:pin(old/f,h,limit) for f,(h,limit) in OLD.items()}
    op=strict(original["stage/pigment-witness.json"],MiB)
    old_png={r["id"]:pin(old/"source"/(r["image"]+".png"),r["png_sha256"],MiB) for r in op["surfaces"]}
    need(len(old_png)==4 and all(rgb_png(p)==(4,4) for p in old_png.values()),"exact original four actual 4x4 source PNGs")
    oldproof=verify_textured(original["stage/character.glb"],original["stage/source-witness.json"],original["stage/pigment-witness.json"],old_png,OLD["source/plan.json"][0])
    need(strict(original["stage/stage-receipt.json"],MiB)["proof"]==oldproof and strict(original["cold/cold-receipt.json"],MiB)["proof"]==oldproof,"exact prior raw/stock/cold proof")
    need(o.is_absolute() and not o.is_relative_to(old) and not old.is_relative_to(o),"fresh separate private root outside prior fixture")
    o=fresh(o,neutral,oldplan,old/"source/textured-source.blend",old/"stage/character.glb",old/"cold/cold-receipt.json")
    h=Path(__file__).resolve().parent;src=o/"source";stage=o/"stage";cold=o/"cold"
    def recheck():
        need(pin(neutral,BS,256*MiB)==prior and pin(oldplan,PS,MiB)==np and all(pin(old/f,digest,limit)==original[f] for f,(digest,limit) in OLD.items()),"all original neutral and nine textured closure inputs unchanged")
        need(all(pin(old/"source"/(r["image"]+".png"),r["png_sha256"],MiB)==old_png[r["id"]] for r in op["surfaces"]),"all original external packed PNG source bytes unchanged")
    try:
        need(invoke(b,h/"create_generic_multisurface_mip128_fixture.py",[neutral,BS,oldplan,PS,src],o/"create.log")==0,"actual separate mip128 pigment source; preserve failure")
        si=inv(src);sr=strict(read(src/"source-receipt.json",MiB),MiB)
        need(sr["schema"]==SCHEMA and sr["source_sha256"]==si["textured-source.blend"] and sr["plan_sha256"]==si["plan.json"]==OLD["source/plan.json"][0] and sr["width"]==sr["height"]==SIDE and sr["native_verified"] is sr["stageable"] is sr["art_accepted"] is False,"actual exact new controlled source receipt")
        plan=src/"plan.json";blend=src/"textured-source.blend"
        need(read(plan,MiB)==original["source/plan.json"],"exact same supported textured plan")
        args=[blend,sr["source_sha256"],plan,sr["plan_sha256"]]
        tool=h/"blender_generic_multisurface_textured_v2.py"
        need(invoke(b,tool,["stage",*args,stage],o/"stage.log")==0,"actual original stock export strict mip128 raw review; preserve failure")
        st=inv(stage);s=strict(read(stage/"stage-receipt.json",MiB),MiB)
        need(s["strict_stock_raw_pass"] is True and all(s[k] is False for k in ("stageable","signed","native_verified","art_accepted")),"actual strict stock receipt")
        need(invoke(b,tool,["cold",*args,stage,st["stage-receipt.json"],cold],o/"cold.log")==0,"actual independent cold source closure")
        c=strict(read(cold/"cold-receipt.json",MiB),MiB);need(c["exact_cold_review"] is True and c["proof"]==s["proof"] and c["pigment_witness_sha256"]==s["pigment_witness_sha256"] and c["actual_export_map_sha256"]==s["actual_export_map_sha256"],"actual independent cold exact proof")
        wr=read(stage/"source-witness.json",MAX_WITNESS);mr=read(stage/"source-map.json",8*MiB);er=read(stage/"actual-export-map.json",8*MiB)
        need(without(wr,MAX_WITNESS,("source_sha256",))==without(original["stage/source-witness.json"],MAX_WITNESS,("source_sha256",)) and
             without(mr,8*MiB,("source_sha256",))==without(original["stage/source-map.json"],8*MiB,("source_sha256",)) and
             without(er,8*MiB,("source_sha256","glb_sha256","witness_sha256","source_map_sha256"))==without(original["stage/actual-export-map.json"],8*MiB,("source_sha256","glb_sha256","witness_sha256","source_map_sha256")),"exact measured source geometry/map/export index identity except source pins")
        pr=read(stage/"pigment-witness.json",MiB);p=strict(pr,MiB);images={}
        need(len(p["surfaces"])==4 and [r["id"] for r in p["surfaces"]]==[r["id"] for r in op["surfaces"]],"exact same four pigment roles/order")
        for i,(row,oldrow) in enumerate(zip(p["surfaces"],op["surfaces"],strict=True)):
            need({k:v for k,v in row.items() if k not in ("png_sha256","size_bytes","width","height")}=={k:v for k,v in oldrow.items() if k not in ("png_sha256","size_bytes","width","height")} and row["width"]==row["height"]==SIDE,"exact source material/sampling/role with explicit 128 dimensions")
            image=pin(src/(row["image"]+".png"),row["png_sha256"],MiB)
            need(image==png128(i) and rgb_png(image)==(SIDE,SIDE) and sha(image)==sr["source_png_sha256"][row["id"]],"actual packed RGB8 source bytes equal independently generated pattern")
            images[row["id"]]=image
        gb=read(stage/"character.glb",64*MiB);proof=verify_textured(gb,wr,pr,images,sr["plan_sha256"])
        need(proof==s["proof"] and len(proof["actual_texture_owners"])==4 and proof["geometry"]["corner_matches"]==24,"actual strict independent final stock proof")
        stock=compare_stock(original["stage/character.glb"],gb)
        need(len(stock["image_views"])==4 and inv(src)==si and inv(stage)==st,"exact actual new source and successful stock unchanged")
        ci=inv(cold);cs=sha(read(cold/"cold-receipt.json",MiB));need(ci=={"cold-receipt.json":cs},"exact actual independent cold output inventory");recheck()
        write(o/"actual-summary.json",canonical({"schema":SCHEMA,"stage_receipt_sha256":st["stage-receipt.json"],"cold_receipt_sha256":cs,"proof":proof,
              "actual_stock_only_image_packing_delta":stock,"prior_and_new_sources_unchanged":True,"native_verified":False,"minification_tested":False,"stageable":False,"art_accepted":False}))
        print("ACTUAL LOCAL MIP128 CONTROLLED DCC STOCK/COLD PASS",flush=True)
    finally:recheck()
if __name__=="__main__":main()
