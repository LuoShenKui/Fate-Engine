#!/usr/bin/env python3
"""Verify closed eyelids with the real authored smile mouth still present.

Uses actual native HD/raw captures; no image synthesis and no art sign-off.
"""
import argparse
import csv
import json
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from review_shino_hair_sequence import capture_hd
from review_shino_cel_material_sequence import capture
from review_shino_expression_sequence import trace

KEEP="custom:JoyMouthPreserve"


def compare_clock(base, preserve):
    a,b=trace(base),trace(preserve)
    # The base joy and blink weights must be identical; only the verified
    # disjoint additional group may differ, always held on unpublished frames.
    initial=dict(a[0][1])["joy"]
    full=[]
    for f,(publication,values) in a.items():
        other,extras=b[f]
        weights=dict(values);new=dict(extras)
        if publication!=other or weights!={k:v for k,v in new.items() if k!=KEEP}:
            raise ValueError(f"Base face publication or blink changed at {f}")
        if set(new)!=set(weights)|{KEEP} or abs(new[KEEP]-initial*weights["blink"])>2e-7:
            raise ValueError(f"Preserve weight not tied to blink at {f}")
        if weights["blink"]==1.0:
            full.append(f)
    if not full or not any(dict(v[1])["blink"]==0.0 for v in a.values()):
        raise ValueError("Missing closed/open control")
    return full


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("proof",type=Path)
    p.add_argument("output",type=Path)
    arg=p.parse_args();root=arg.proof;out=arg.output
    base=root/"hd-lower-blink-front-conservative"
    preserve=root/"hd-lower-blink-front-preserve"
    x,y=capture_hd(base),capture_hd(preserve)
    physical=lambda cap:[r for r in cap[0] if r[0]!="StreetExpression"]
    if physical(x)!=physical(y) or x[1]!=y[1]:
        raise ValueError("HD camera or body changed")
    full=compare_clock(base,preserve)
    if 71 not in full:raise ValueError("Front-facing HD frame must be a fully closed blink")
    a,b=np.asarray(x[3][71]),np.asarray(y[3][71])
    delta=np.any(a!=b,axis=2)
    ys,xs=np.where(delta)
    # Explicit front-view eye region: eyebrows and eyelids must be
    # unaffected by the lower-face subset. Do not lower the gate to
    # conceal the rejected all-exclusive candidate's 1297 changed pixels.
    eye_roi=(500,330,780,438);rx0,ry0,rx1,ry1=eye_roi
    if delta[ry0:ry1,rx0:rx1].any():
        raise ValueError("Closed eye region changed during mouth preservation")
    mouth_roi=(550,450,730,540);mx0,my0,mx1,my1=mouth_roi
    changed=int(delta[my0:my1,mx0:mx1].sum())
    if changed<100:raise ValueError("No visible preserved mouth at closed front")
    for f in (26,49,60,82,93):
        # All six HD samples are known fixed ticks. Open samples must be
        # pixel-identical, regardless of target metadata appended to the model.
        if dict(trace(base)[f][1])["blink"]==0 and x[2][f]!=y[2][f]:
            raise ValueError(f"Open pose changed at {f}")
    out.mkdir()
    contact=Image.new("RGB",(400*2,590),"#18202c");draw=ImageDraw.Draw(contact)
    for i,(cap,label) in enumerate(((x,"Legacy crossfade: mouth lost"),(y,"Independent: author smile held"))):
        draw.text((i*400+8,5),label+" | native 720p crop",fill="white")
        contact.paste(cap[3][71].crop((430,160,830,720)),(i*400,30))
    contact.save(out/"independent-blink-front.jpg",quality=96)
    result=dict(hd_front_frame=71,eye_roi=eye_roi,eye_changed=0,mouth_roi=mouth_roi,
        mouth_pixels_changed=changed,bbox=[int(xs.min()),int(ys.min()),int(xs.max()),int(ys.max())],
        full_blink_frames=full,visual_acceptance=False)
    old=capture(root/"face-detail-neutral-eye")
    neutral=capture(root/"lower-legacy-neutral-eye")
    if old[:3]!=neutral[:3]:raise ValueError("Legacy zero-expression image changed")
    result["legacy_exact_96_of_96"]=True
    for tag,ref,can in (
        ("near","lower-conservative-eye","lower-preserve-eye"),
        ("sprint","face-detail-live-wide","lower-preserve-wide"),
        ("mood","face-detail-live-low","lower-preserve-low"),
    ):
        base,change=root/ref,root/can
        a,b=capture(base),capture(change)
        if a[:2]!=b[:2]:raise ValueError(f"{tag} physical trajectory changed")
        closed=compare_clock(base,change)
        t=trace(base)
        for f in a[2]:
            if dict(t[f][1])["blink"]==0 and a[2][f]!=b[2][f]:
                raise ValueError(f"{tag}: open frame {f} changed")
        if tag=="mood":
            mood=lambda n:[r for r in csv.reader(n.with_suffix(".log").read_text().splitlines()) if r and r[0]=="StreetMood"]
            if mood(base)!=mood(change) or {int(r[2]) for r in mood(change)}!={0,1,2,3,4}:
                raise ValueError("Mood sequence changed")
        result[tag]=dict(raw_frames=len(b[2]),same_camera_pose_physics=True,
            changed_frames=sum(a[2][f]!=b[2][f] for f in a[2]),closed_frames=closed,
            legacy_open_frames_exact=True)
    (out/"receipt.json").write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps(result))


if __name__=="__main__":
    main()
