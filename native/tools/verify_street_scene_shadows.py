#!/usr/bin/env python3
"""Verify the new native cast-shadow feature in real moving street captures."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw
from review_street_morph_sequence import W, H, COUNT, curve
from verify_garden_canopy import hashes, replay


def source_contract(root,before,after):
    a,b=map(hashes,(root/before,root/after))
    if a.keys()!=b.keys():
        raise ValueError("Shadow profiles must not introduce or remove any asset")
    old,new=[json.loads((root/name/"fate.project.json").read_bytes()) for name in (before,after)]
    expected={"fate.project.json"}
    for prior,candidate in zip(old["fidelity"]["presets"],new["fidelity"]["presets"],strict=True):
        name=prior["path"]
        if name!=candidate["path"] or prior["sha256"]!=a[name] or candidate["sha256"]!=b[name]:
            raise ValueError("Fidelity preset signature mismatch")
        expected.add(name)
        prior["sha256"]=candidate["sha256"]
        p,q=[json.loads((root/variant/name).read_bytes()) for variant in (before,after)]
        spec=q.pop("scene_shadows")
        if p!=q or spec!={"strength":.66,"softness_texels":1.25,"tint_linear":[.52,.66,.85]}:
            raise ValueError("Only the environment shadow profile may be changed")
    if old!=new or {i for i in a if a[i]!=b[i]}!=expected:
        raise ValueError("Any changed role, asset, component, Recipe or scene key invalidates this comparison")
    return len(a)-len(expected)


def motion_pair(root,course,before,after,output):
    a,b=(replay(root,v,course,"proof") for v in (before,after))
    if a[2:]!=b[2:]:
        raise ValueError("Shadow scene changed root motion, camera, pose/held cadence or ground state")
    selection=(24,57,89,116)
    lut=[curve(i) for i in range(256)]*3
    panel=Image.new("RGB",(W*len(selection),2*(H+23)),"#222222")
    draw=ImageDraw.Draw(panel)
    counts=[]
    brighten=0
    with a[0].open("rb") as old,b[0].open("rb") as new:
        for off,on in zip(a[1],b[1],strict=True):
            frame,d0,_=off
            data=(old.read(W*H*4),new.read(W*H*4))
            if list(map(lambda x:sha256(x).hexdigest(),data))!=[d0,on[1]]:
                raise ValueError("Raw moving captures differ from the recorded frame hashes")
            imgs=tuple(Image.frombytes("RGBA",(W,H),d).convert("RGB") for d in data)
            change=ImageChops.difference(*imgs)
            flags=change.point(([0]+[255]*255)*3).split()
            mask=ImageChops.lighter(ImageChops.lighter(flags[0],flags[1]),flags[2])
            counts.append(mask.histogram()[255])
            brighter=ImageChops.subtract(imgs[1],imgs[0]).split()
            brighten+=sum(sum(ch.histogram()[3:]) for ch in brighter)
            if int(frame) in selection:
                x=W*selection.index(int(frame))
                for i,im in enumerate(imgs):
                    y=i*(H+23)
                    draw.text((x+10,y+4),f"{course} / {'shadow off' if not i else 'shadow on'} / frame {frame}",fill="white")
                    panel.paste(im.point(lut),(x,y+23))
        if old.read(1) or new.read(1):
            raise ValueError("Unexpected extra capture data")
    if max(counts)<1000 or sum(n>100 for n in counts)<48 or brighten>32:
        raise ValueError(f"Shadow effect absent or unexpectedly brightens the scene: max={max(counts)} brightened samples={brighten}")
    panel.save(output/f"{after}-{course}-shadow-orbit.png")
    return {"frames":168,"pairs":COUNT,"exact_camera_physics_pose_trace":True,
            "orbit_degrees":round(a[4],3),"min_changed_pixels":min(counts),"max_changed_pixels":max(counts),
            "frames_with_nontrivial_change":sum(n>100 for n in counts),
            "unexpected_brightened_channel_samples":brighten}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("capture_root",type=Path)
    p.add_argument("--sunny",action="store_true")
    args=p.parse_args()
    root=args.capture_root.resolve(strict=True)
    before,after=("fit-sunny-control","fit-sunny-shadow") if args.sunny else ("fit-returns","fit-shadow")
    report={"signed_preset_only":True,"unchanged_source_files":source_contract(root,before,after)}
    output=root/"proof"
    report["routes"]={course:motion_pair(root,course,before,after,output) for course in ("center","crossing")}
    (output/f"{after}-motion-report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))


if __name__=="__main__":
    main()
