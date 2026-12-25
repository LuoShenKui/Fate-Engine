#!/usr/bin/env python3
"""Validate actual native 720p hair art candidates, without grading aesthetic quality."""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path

import numpy as np
from PIL import Image,ImageDraw
from review_shino_cel_material_sequence import LUT

WIDTH,HEIGHT=1280,720
FRAMES=(26,49,60,71,82,93)
SIZE=WIDTH*HEIGHT*4


def capture_hd(directory):
    log=directory.with_suffix(".log").read_text()
    if "Doorless project smoke: 168 runtime frames" not in log or not log.rstrip().endswith("Fate Native Room GPU bootstrap exited cleanly."):
        raise ValueError("Native HD run not complete")
    rows=list(csv.reader(log.splitlines()))
    if [r for r in rows if r and r[0]=="StreetCameraMorphResolution"]!=[["StreetCameraMorphResolution","1280","720"]]:
        raise ValueError("Expected actual native 720p raster")
    trace=[r for r in rows if r and r[0] in {"StreetCamera","Sole","StreetExpression"}]
    hashes={int(r[1]):(r[2],r[3]) for r in rows if r and r[0]=="StreetCameraMorphPixels"}
    angles={}
    for r in rows:
        if r and r[0]=="StreetCameraMorphWeight":
            x,y,z=map(float,r[3:6]); f=int(r[1])
            angle=math.degrees(math.atan2(x,z))
            if f in angles and angles[f]!=angle: raise ValueError("Head-space disagreement")
            angles[f]=angle
    if tuple(hashes)!=FRAMES or set(angles)!=set(FRAMES):
        raise ValueError("Incomplete HD angle samples")
    images={}
    for index,name in enumerate(("enabled.rgba","disabled.rgba")):
        path=directory/name
        if path.stat().st_size!=SIZE*len(FRAMES):
            raise ValueError("Raw HD byte count changed")
        with path.open("rb") as raw:
            for f in FRAMES:
                data=raw.read(SIZE)
                if hashlib.sha256(data).hexdigest()!=hashes[f][index]:
                    raise ValueError(f"Native raw SHA mismatch at {f}")
                if index==0:
                    images[f]=Image.frombytes("RGBA",(WIDTH,HEIGHT),data).convert("RGB").point(LUT)
    return trace,angles,hashes,images


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("reference",type=Path)
    p.add_argument("anchor",type=Path)
    p.add_argument("painted",type=Path)
    p.add_argument("locks",type=Path)
    p.add_argument("output",type=Path)
    args=p.parse_args()
    data={name:capture_hd(getattr(args,name)) for name in ("reference","anchor","painted","locks")}
    ref=data["reference"]
    for name,v in data.items():
        if v[:2]!=ref[:2]: raise ValueError(f"{name}: physical/camera/facial trajectory changed")
    args.output.mkdir()
    review=Image.new("RGB",(1200,1180),"#18202c")
    draw=ImageDraw.Draw(review)
    for col,f in enumerate((82,71,60)):
        for row,name in enumerate(("reference","locks")):
            im=data[name][3][f].crop((430,160,830,720))
            y=row*590;x=col*400
            draw.text((x+8,y+5),f"{name} | {ref[1][f]:+.1f} degrees | native 720p crop",fill="white")
            review.paste(im,(x,y+30))
    review.save(args.output/"hair-head-review.jpg",quality=96)
    six=Image.new("RGB",(1280,6*390),"#18202c");draw=ImageDraw.Draw(six)
    stats=[]
    for j,f in enumerate(FRAMES):
        a=np.asarray(data["painted"][3][f]);b=np.asarray(data["locks"][3][f])
        changed=np.any(a!=b,axis=2); ys,xs=np.where(changed)
        stats.append(dict(frame=f,yaw=ref[1][f],changed_geometry_pixels=int(changed.sum()),
                          changed_bbox=[int(xs.min()),int(ys.min()),int(xs.max()),int(ys.max())] if len(xs) else None))
        for i,name in enumerate(("reference","locks")):
            x=i*640;y=j*390;draw.text((x+7,y+6),f"{name} | {ref[1][f]:+.1f} degrees",fill="white")
            six.paste(data[name][3][f].resize((640,360),Image.Resampling.LANCZOS),(x,y+25))
    six.save(args.output/"hair-six-angles.jpg",quality=94)
    # Explicit preselected shoulder crop from the +45-degree diagnostic frame.
    # Bright pixels include exposed white shirt, not a specular highlight.
    # The art review uses this count only as gap-closure evidence, never a
    # quality score or a requirement that all legitimate gaps disappear.
    a=np.asarray(data["painted"][3][60]); b=np.asarray(data["locks"][3][60])
    roi=(630,510,715,690); x0,y0,x1,y1=roi
    aa=a[y0:y1,x0:x1];bb=b[y0:y1,x0:x1]
    bright_a=np.all(aa>=180,axis=2);bright_b=np.all(bb>=180,axis=2)
    gap=dict(roi=roi,bright_before=int(bright_a.sum()),bright_after=int(bright_b.sum()),
             bright_to_dark=int((bright_a&~bright_b).sum()),dark_to_bright=int((~bright_a&bright_b).sum()))
    out=dict(native_resolution=[WIDTH,HEIGHT],same_camera_pose_physics=True,
             hd_angles_verified=len(FRAMES),lower_lock_comparison=stats,shoulder_gap=gap,visual_acceptance=False)
    (args.output/"hd-receipt.json").write_text(json.dumps(out,indent=2)+"\n")
    print(json.dumps(out))


if __name__=="__main__":
    main()
