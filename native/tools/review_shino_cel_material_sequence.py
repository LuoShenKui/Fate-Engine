#!/usr/bin/env python3
"""Review same-tick head-space angles and original native material A/B.

This checks evidence integrity and compares pose/camera trajectory, not whether
the aesthetic has been approved. Output is an actual rendered contact sheet.
"""
import argparse
import csv
import hashlib
import json
import math
from pathlib import Path

from PIL import Image, ImageDraw

W,H,FIRST,COUNT=640,360,24,96
SIZE=W*H*4
LUT=[round(255*(12.92*i/255 if i/255<=.0031308 else 1.055*(i/255)**(1/2.4)-.055)) for i in range(256)]*3


def digest(data):
    return hashlib.sha256(data).hexdigest()


def capture(directory):
    log=directory.with_suffix(".log").read_text()
    if "Doorless project smoke: 168 runtime frames" not in log or not log.rstrip().endswith("Fate Native Room GPU bootstrap exited cleanly."):
        raise ValueError("Native runtime was not complete")
    rows=list(csv.reader(log.splitlines()))
    trajectory=[tuple(r) for r in rows if r and r[0] in {"StreetCamera","Sole"}]
    hashes={int(r[1]):r[2] for r in rows if r and r[0]=="StreetCameraMorphPixels"}
    angles={}
    for r in rows:
        if r and r[0]=="StreetCameraMorphWeight":
            x,y,z=map(float,r[3:6])
            angle=(math.degrees(math.atan2(x,z)),math.degrees(math.atan2(y,math.hypot(x,z))))
            key=int(r[1])
            if key in angles and angles[key]!=angle:
                raise ValueError("Head-space angle disagrees across face primitives")
            angles[key]=angle
    if set(hashes)!=set(range(FIRST,FIRST+COUNT)) or set(angles)!=set(hashes):
        raise ValueError("Incomplete rendered 360 degree sequence")
    if (directory/"enabled.rgba").stat().st_size!=COUNT*SIZE:
        raise ValueError("Raw sequence size disagrees")
    frames={}
    with (directory/"enabled.rgba").open("rb") as raw:
        for i in range(FIRST,FIRST+COUNT):
            frame=raw.read(SIZE)
            if digest(frame)!=hashes[i]:
                raise ValueError(f"Frame {i} SHA mismatch")
            frames[i]=Image.frombytes("RGBA",(W,H),frame).convert("RGB").point(LUT)
    return trajectory,angles,hashes,frames


def difference(a,b):
    from PIL import ImageChops
    return sum(t!=(0,0,0) for t in ImageChops.difference(a,b).getdata())


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("reference",type=Path)
    p.add_argument("candidate",type=Path)
    p.add_argument("output",type=Path)
    args=p.parse_args()
    a,b=capture(args.reference),capture(args.candidate)
    if a[0]!=b[0] or a[1]!=b[1]:
        raise ValueError("Camera, pose clock or physics trajectory changed")
    args.output.mkdir()
    angles=(-90,-45,0,45,90,180)
    samples=[]
    for angle in angles:
        frame=min(a[1],key=lambda i:abs((a[1][i][0]-angle+180)%360-180))
        yaw,pitch=a[1][frame]
        samples.append(dict(target_yaw=angle,frame=frame,actual_yaw=yaw,head_pitch=pitch,
                            changed_display_rgb_pixels=difference(a[3][frame],b[3][frame]),
                            reference_linear_rgba_sha256=a[2][frame],candidate_linear_rgba_sha256=b[2][frame]))
        a[3][frame].save(args.output/f"before-{angle}.png")
        b[3][frame].save(args.output/f"after-{angle}.png")
    # Three columns, two pairs of rows so actual face/side/back are legible.
    canvas=Image.new("RGB",(1920,1600),"#17202c")
    draw=ImageDraw.Draw(canvas)
    draw.text((12,10),"FATE ENGINE - ACTUAL NATIVE CHARACTER REVIEW / SAME STREET, CAMERA AND POSE",fill="white")
    for k,s in enumerate(samples):
        x=(k%3)*W;y=40+(k//3)*(H*2+56)
        label=f"{s['target_yaw']:+d} deg  /  frame {s['frame']}  /  source Bishoujo"
        draw.text((x+7,y),label,fill="white")
        canvas.paste(a[3][s["frame"]],(x,y+20))
        draw.text((x+7,y+H+24),"CEL MATERIAL CANDIDATE",fill="white")
        canvas.paste(b[3][s["frame"]],(x,y+H+44))
    canvas.save(args.output/"character-review.jpg",quality=93)
    result=dict(same_camera_pose_physics=True,verified_raw_frames_each=COUNT,
                samples=samples,visual_acceptance=False)
    (args.output/"receipt.json").write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps(result))


if __name__=="__main__":
    main()
