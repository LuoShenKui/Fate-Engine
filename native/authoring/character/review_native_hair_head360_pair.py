"""Compare exact matched native head360 bind-pose PNG receipts, never fabricate a view."""
import hashlib,json,sys
from pathlib import Path
from PIL import Image,ImageDraw
import numpy as np

ANGLES=[0,45,90,135,180,-135,-90,-45]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def need(v,s):
    if not v:raise ValueError(s)
def main(base,candidate,base_sha,candidate_sha,renderer_binary,out):
    need(not out.exists() and out.parent.is_dir(),"Fresh review directory required")
    ar=base/"look-review.json";br=candidate/"look-review.json"
    a=json.loads(ar.read_text());b=json.loads(br.read_text())
    for d,digest in ((a,base_sha),(b,candidate_sha)):
        need(d["schema"]=="fate.native.head-inspection.v1" and d["capture_mode"]=="head360_bind_pose" and
             d["character_sha256"]==digest and d["renderer"]=="Vulkan offscreen" and d["pose"]["kind"]=="bind" and
             d["pose"]["animation_advanced"] is False and d["pose"]["physics_advanced"] is False and d["pose"]["expression"]=="neutral" and
             d["project_modified"] is False and d["visual_accepted"] is False and len(d["images"])==24 and
             d["anchor_node"]=="Fate_Head","Expected actual completed exact original native bind pose head360")
    need(all(a[k]==b[k]for k in ("framing","scene_sha256","recipe_sha256","material_sha256","identity_sha256")),"Native comparison framing/scene/recipe/material differed")
    # Retired mesh owners change the full matrix list/hash; compare exact
    # named rig separately using native pose audit, never pretend the
    # complete node matrix digest is identical after graph compaction.
    out.mkdir();rows=[];aimg={};bimg={}
    keys=("file","profile","azimuth_degrees","camera_eye","camera_target","preset_sha256","ramp_sha256","viewport_samples","pixels","scene_key_light","actor_key_light","actor_key_space")
    for i,(x,y)in enumerate(zip(a["images"],b["images"])):
        need(all(x[k]==y[k]for k in keys) and x["azimuth_degrees"]==ANGLES[i%8],"Native exact same shot camera/light/style mismatch")
        pa=base/x["file"];pb=candidate/y["file"]
        need(sha(pa)==x["sha256"] and sha(pb)==y["sha256"],"Actual native PNG receipt hash mismatch")
        ia=Image.open(pa).convert("RGB");ib=Image.open(pb).convert("RGB")
        need(ia.size==ib.size==(640,480),"Actual native PNG dimensions differ")
        m=np.asarray(ia,dtype=np.int16);n=np.asarray(ib,dtype=np.int16)
        delta=np.abs(m-n);counts=int(np.count_nonzero(np.any(delta,axis=2)))
        rows.append({"file":x["file"],"profile":x["profile"],"azimuth":x["azimuth_degrees"],
            "base_png_sha256":x["sha256"],"candidate_png_sha256":y["sha256"],"base_linear_rgba_sha256":x["linear_rgba_sha256"],
            "candidate_linear_rgba_sha256":y["linear_rgba_sha256"],"changed_rgb_pixels":counts,"rgb_mean_absolute_delta":float(delta.mean())})
        aimg[i]=ia;bimg[i]=ib
    sheets=[]
    for look in range(3):
        w,h=320,240;label=24
        sheet=Image.new("RGB",(w*4,(h+label)*4),(22,23,27));draw=ImageDraw.Draw(sheet)
        for j in range(8):
            i=look*8+j;c=j%4;block=j//4
            for r,(im,tag)in enumerate(((aimg[i],"Prior full-v3 V03"),(bimg[i],"F02 + L04 + V03"))):
                x=c*w;y=(block*2+r)*(h+label)
                draw.text((x+5,y+5),f"{tag} | {ANGLES[j]} deg",fill="white")
                sheet.paste(im.resize((w,h),Image.Resampling.LANCZOS),(x,y+label))
        p=out/f"matched-{look+1}-{rows[look*8]['profile']}.png";sheet.save(p);sheets.append({"file":p.name,"sha256":sha(p)})
    rec={"scope":"Actual native same-camera bind-pose head360 comparison; presentation only, not art or hardware acceptance",
         "renderer_binary_sha256":sha(renderer_binary),"prior_look_receipt_sha256":sha(ar),"candidate_look_receipt_sha256":sha(br),
         "prior_character_sha256":base_sha,"candidate_character_sha256":candidate_sha,"prior_full_node_pose_sha256":a["pose"]["matrices_sha256"],
         "candidate_full_node_pose_sha256":b["pose"]["matrices_sha256"],"same_framing_scene_recipe_material_light_style":True,
         "native_matched_view_pairs":24,"views":rows,"contact_sheets":sheets,"art_accepted":False}
    with (out/"matched-review.json").open("x")as f:json.dump(rec,f,indent=2);f.write("\n")
    print("Exact native matched capture pairs",len(rows),"changed",sum(r["changed_rgb_pixels"]>0 for r in rows))
if __name__=="__main__":
    a=sys.argv[1:];main(Path(a[0]),Path(a[1]),a[2],a[3],Path(a[4]),Path(a[5]))
