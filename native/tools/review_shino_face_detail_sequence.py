#!/usr/bin/env python3
"""Verify native face texture art against the same hair/actor/camera/expression."""
import argparse
import csv
import json
from pathlib import Path

import numpy as np
from PIL import Image,ImageDraw
from review_shino_hair_sequence import capture_hd,FRAMES
from review_shino_cel_material_sequence import capture
from review_shino_expression_sequence import trace


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("proof",type=Path)
    p.add_argument("output",type=Path)
    a=p.parse_args();root=a.proof;out=a.output
    pairs={
      "neutral":("hd-hair-art-locks","face-detail-hd-neutral"),
      "joy":("face-baseline-hd-joy","face-detail-hd-joy"),
    }
    out.mkdir()
    hd={};result={}
    for tag,(base,changed) in pairs.items():
        x,y=capture_hd(root/base),capture_hd(root/changed)
        if x[:2]!=y[:2]:raise ValueError(f"{tag}: pose, camera or expression changed")
        counts=[]
        for f in FRAMES:
            delta=np.any(np.asarray(x[3][f])!=np.asarray(y[3][f]),axis=2)
            ys,xs=np.where(delta)
            counts.append(dict(frame=f,yaw=x[1][f],pixels=int(delta.sum()),
                bbox=[int(xs.min()),int(ys.min()),int(xs.max()),int(ys.max())] if len(xs) else None))
        if counts[0]["pixels"]!=0 or min(counts[i]["pixels"] for i in (2,3,4))<10:
            raise ValueError(f"{tag}: face art must not change back-facing images; front/3/4 must change")
        hd[tag]=(x,y);result[tag+"_hd"]=counts
    # Actual native 720p crops with no invented detail or upsampling.
    contact=Image.new("RGB",(400*4,590*3),"#18202c");draw=ImageDraw.Draw(contact)
    for row,f in enumerate((82,71,60)):
        for col,(tag,i) in enumerate((("neutral",0),("neutral",1),("joy",0),("joy",1))):
            cap=hd[tag][i]; im=cap[3][f].crop((430,160,830,720))
            y=row*590;x=col*400
            draw.text((x+6,y+5),f"{tag} {'before' if i==0 else 'cel art'} | {cap[1][f]:+.1f} deg",fill="white")
            contact.paste(im,(x,y+30))
    contact.save(out/"face-detail-hd-compare.jpg",quality=95)
    live=capture_hd(root/"face-detail-hd-live")
    t=trace(root/"face-detail-hd-live")
    blink=Image.new("RGB",(400*3,590),"#18202c");draw=ImageDraw.Draw(blink)
    for col,f in enumerate((71,82,93)):
        x=col*400
        draw.text((x+5,5),f"actual frame {f}, blink={dict(t[f][1])['blink']:.2f}",fill="white")
        blink.paste(live[3][f].crop((430,160,830,720)),(x,30))
    blink.save(out/"face-detail-live-blink.jpg",quality=94)
    # Complete original native full-cadence sequence data, including mood
    # and facial traces; not merely selected stills.
    for tag,base,changed in [
      ("neutral","hair-locks-final-neutral-eye","face-detail-neutral-eye"),
      ("sprint","hair-locks-final-live-wide","face-detail-live-wide"),
      ("mood","hair-locks-final-live-low","face-detail-live-low"),
    ]:
        x,y=capture(root/base),capture(root/changed)
        if x[:2]!=y[:2] or trace(root/base)!=trace(root/changed):
            raise ValueError(f"{tag}: actual native motion traces differ")
        if tag=="mood":
            m=lambda n:[r for r in csv.reader((root/(n+".log")).read_text().splitlines()) if r and r[0]=="StreetMood"]
            if m(base)!=m(changed) or {int(r[2]) for r in m(base)}!={0,1,2,3,4}:
                raise ValueError("Mood trajectory changed")
        result[tag]=dict(raw_frames=len(y[2]),same_camera_pose_physics_and_facial_clock=True,
                         changed_frames=sum(x[2][f]!=y[2][f] for f in x[2]))
    result["visual_acceptance"]=False
    (out/"receipt.json").write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps(result))


if __name__=="__main__":
    main()
