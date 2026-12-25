#!/usr/bin/env python3
"""Verify the actual native authored facial-expression replay, without grading art.

The reference is the preceding material-only candidate. All runs should use
the same original street, camera, physics and body motion. Explicit zero
expression on the new executable must reproduce every old pixel exactly.
"""
import argparse
import csv
import hashlib
import json
from pathlib import Path
from PIL import Image, ImageDraw
from review_shino_cel_material_sequence import capture, difference, W, H


def trace(directory):
    rows = list(csv.reader(directory.with_suffix(".log").read_text().splitlines()))
    samples = {int(r[1]): (int(r[2]), tuple((r[i], float(r[i+1])) for i in range(3,len(r),2)))
               for r in rows if r and r[0]=="StreetExpression"}
    if set(samples)!=set(range(168)):
        raise ValueError("Expected 168 expression exposure records")
    for frame in range(1,168):
        publish, value = samples[frame]
        if not publish and value!=samples[frame-1][1]:
            raise ValueError("Unpublished expression changed during a held pose")
    return samples


def row_image(draw, canvas, y, frame, yaw, images, labels):
    for col,(image,label) in enumerate(zip(images,labels)):
        x=col*W
        draw.text((x+8,y+7),f"{label} | frame {frame}, yaw {yaw:.1f}",fill="white")
        canvas.paste(image,(x,y+30))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("reference",type=Path)
    p.add_argument("neutral",type=Path)
    p.add_argument("joy",type=Path)
    p.add_argument("blink",type=Path)
    p.add_argument("live",type=Path)
    p.add_argument("output",type=Path)
    a=p.parse_args()
    baseline=capture(a.reference)
    neutral=capture(a.neutral)
    if baseline[:3]!=neutral[:3]:
        raise ValueError("Explicit expression-off changed prior native baseline")
    data={name:capture(getattr(a,name)) for name in ("joy","blink","live")}
    for name,candidate in data.items():
        if neutral[:2]!=candidate[:2]:
            raise ValueError(f"{name} changed body physics, pose or camera")
    timeline={name:trace(getattr(a,name)) for name in ("neutral","joy","blink","live")}
    if any(dict(v[1]).get("joy")!=0.0 for v in timeline["neutral"].values()):
        raise ValueError("Neutral expression not off")
    if any(dict(v[1]).get("joy")!=1.0 for v in timeline["joy"].values()):
        raise ValueError("Joy not held")
    if any(dict(v[1]).get("blink")!=1.0 for v in timeline["blink"].values()):
        raise ValueError("Blink not held")
    live=timeline["live"]
    if set(v[0] for v in live.values())!={0,1} or sum(v[0] for v in live.values()) not in (33,34):
        raise ValueError("Unexpected 12 Hz publication cadence")
    blink_weights=[dict(v[1])["blink"] for v in live.values()]
    if min(blink_weights)!=0 or max(blink_weights)<.99:
        raise ValueError("Timed blink failed to close and reopen")
    a.output.mkdir()
    canvas=Image.new("RGB",(W*3,(H+30)*3),"#17202c")
    draw=ImageDraw.Draw(canvas)
    samples=[]
    for j,yaw in enumerate((-45,0,45)):
        frame=min(neutral[1],key=lambda f:abs((neutral[1][f][0]-yaw+180)%360-180))
        images=[neutral[3][frame],data["joy"][3][frame],data["blink"][3][frame]]
        changed=[difference(images[0],image) for image in images[1:]]
        if min(changed)<10:
            raise ValueError(f"Authored facial expression insufficient pixel change at {yaw} deg")
        row_image(draw,canvas,j*(H+30),frame,neutral[1][frame][0],images,["Neutral","Authored joy","Authored blink"])
        samples.append(dict(yaw=neutral[1][frame][0],frame=frame,joy_changed=changed[0],blink_changed=changed[1]))
    canvas.save(a.output/"face-expression-compare.jpg",quality=94)
    active=[f for f in neutral[1] if dict(live[f][1])["blink"]>=.99]
    if not active:
        raise ValueError("No closed-eye sample in the actual rendered sequence")
    chosen=min(active,key=lambda f:abs(neutral[1][f][0]))
    before=min((f for f in neutral[1] if f<chosen and dict(live[f][1])["blink"]==0),key=lambda f:chosen-f)
    after=min((f for f in neutral[1] if f>chosen and dict(live[f][1])["blink"]==0),key=lambda f:f-chosen)
    motion=Image.new("RGB",(W*3,H+60),"#17202c")
    draw=ImageDraw.Draw(motion)
    for col,(f,label) in enumerate(zip((before,chosen,after),("Open","Held closed","Open"))):
        draw.text((col*W+8,8),f"{label} | frame {f} | actual 12 Hz pose | blink={dict(live[f][1])['blink']:.3f}",fill="white")
        motion.paste(data["live"][3][f],(col*W,40))
    motion.save(a.output/"blink-exposure.jpg",quality=94)
    result=dict(neutral_matches_prior_96_frames=True,same_camera_pose_physics=True,samples=samples,
                expression_publications=sum(v[0] for v in live.values()),live_blink_samples=[before,chosen,after],
                live_blink_values=[dict(live[f][1])["blink"] for f in (before,chosen,after)],visual_acceptance=False)
    (a.output/"receipt.json").write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps(result))


if __name__=="__main__":
    main()
