#!/usr/bin/env python3
"""Prove isolated canopy authorship; compare raw native 360-degree replay pairs."""
import argparse
from hashlib import sha256
import json
import math
from pathlib import Path
import struct

from PIL import Image, ImageChops, ImageDraw

from author_garden_canopy import CANOPY, ROAD, hidden_shrubs
from review_street_morph_sequence import COUNT, FIRST, H, W, curve


def hashes(root):
    return {p.relative_to(root).as_posix():sha256(p.read_bytes()).hexdigest()
            for p in root.rglob("*") if p.is_file()}


def asset_contract(control, candidate):
    before,after=map(hashes,(control,candidate))
    mesh,manifest=f"{ROAD}/mesh.glb",f"{ROAD}/mesh.asset.json"
    added={f"{CANOPY}/mesh.glb",f"{CANOPY}/mesh.asset.json"}
    pair=(control,candidate)
    recipes=[json.loads((d/"scene.recipe.json").read_bytes()) for d in pair]
    extra=recipes[1]["static_instances"].pop()
    if (set(before)-set(after) or set(after)-set(before)!=added or
        {key for key in before if before[key]!=after[key]}!={mesh,manifest,"scene.recipe.json"} or
        extra.get("id")!=CANOPY or extra.get("collision_mode")!="visual_only" or
        extra.get("runtime_sha256")!=after[f"{CANOPY}/mesh.glb"]):
        raise ValueError("Canopy must be the only added, and must be a signed visual-only layer")
    for (state,r) in enumerate(recipes):
        instances=[i for i in r["static_instances"] if i["id"]==ROAD]
        if len(instances)!=1 or instances[0].pop("runtime_sha256")!=(before,after)[state][mesh]:
            raise ValueError("Recipe must pin both revisions of the original road")
    if recipes[0]!=recipes[1]:
        raise ValueError("The scene, physical modes and placements must not change")
    old,new=((d/mesh).read_bytes() for d in pair)
    pull=lambda blob: blob[20+struct.unpack_from("<I",blob,12)[0]:]
    if pull(new)!=pull(old) or hidden_shrubs(old)!=new:
        raise ValueError("Only original west-shrub opacity may change; all vertex/texture bytes must match")
    return {"unchanged_source_files":len(before)-3,"road_binary_chunk_identical":True,
            "canopy_asset_sha256":extra["runtime_sha256"]}


def replay(folder, variant, course, report_folder="canopy-proof"):
    name=f"{variant}-{course}"
    log=(folder/report_folder/f"{name}.log").read_text()
    def rows(label):
        return [line.split(",")[1:] for line in log.splitlines() if line.startswith(label+",")]
    frames=rows("StreetCameraMorphPixels")
    if ("Doorless project smoke: 168 runtime frames" not in log or
        list(map(lambda row:int(row[0]),frames))!=list(range(FIRST,FIRST+COUNT))):
        raise ValueError("Expected a full native runtime replay with all captured frames")
    sole,camera=rows("Sole"),rows("StreetCamera")
    # The original center spawn settles a few ticks before movement input;
    # preserve those rows in the exact comparison, too.
    grounded_from=12 if course in ("center","sprint") else 0
    if len(sole)!=168 or len(camera)!=168 or any(row[2]!="1" for row in sole[grounded_from:]):
        raise ValueError("Missing full motion trace or route lost ground support")
    yaw=[math.degrees(math.atan2(float(r[5])-float(r[2]),float(r[7])-float(r[4]))) for r in camera[FIRST:FIRST+COUNT]]
    motion=sum(abs(math.remainder(b-a,360)) for a,b in zip(yaw,yaw[1:]))
    if motion<360 or (course not in ("center","sprint") and float(sole[-1][6])<.065):
        raise ValueError("Incomplete orbit or crossing failed to climb to the terrace")
    present=[row[:2] for row in rows("StreetCameraMorph")]
    return (folder/f"{name}-pixels"/"enabled.rgba",frames,sole,camera,motion,present)


def compare(folder,course,output, variants=("fit-garden","fit-canopy"),
            labels_text=("blockout","canopy"), report_folder="canopy-proof"):
    a,b=(replay(folder,x,course,report_folder) for x in variants)
    if a[2:]!=b[2:]:
        raise ValueError("Visual art changed actual motion, camera, or held-pose publication")
    selection=(24,57,89,116)
    menu=Image.new("RGB",(W*len(selection),2*(H+23)),"#222222")
    labels=ImageDraw.Draw(menu)
    lut=[curve(i) for i in range(256)]*3
    counts=[]
    with a[0].open("rb") as old,b[0].open("rb") as new:
        for before,after in zip(a[1],b[1],strict=True):
            frame,d0,_=before
            data=(old.read(W*H*4),new.read(W*H*4))
            if list(map(lambda x:sha256(x).hexdigest(),data))!=[d0,after[1]]:
                raise ValueError("Raw pixels do not match the native render log")
            imgs=tuple(Image.frombytes("RGBA",(W,H),d).convert("RGB") for d in data)
            diff=ImageChops.difference(*imgs)
            flags=diff.point(([0]+[255]*255)*3).split()
            mask=ImageChops.lighter(ImageChops.lighter(flags[0],flags[1]),flags[2])
            counts.append(mask.histogram()[255])
            if int(frame) in selection:
                x=W*selection.index(int(frame))
                for i,im in enumerate(imgs):
                    y=i*(H+23)
                    labels.text((x+10,y+4),f"{course} / {labels_text[i]} / frame {frame}",fill="white")
                    menu.paste(im.point(lut),(x,y+23))
        if old.read(1) or new.read(1):
            raise ValueError("Unexpected extra native capture frames")
    if course!="center" and (max(counts)<1000 or sum(v>0 for v in counts)<24):
        raise ValueError("Art does not register across the actual crossing sequence")
    if course=="center" and max(counts)>W*H*.12:
        raise ValueError("West art dominates more than 12% of a main-street frame")
    menu.save(output/f"{course}-paired-orbit.png")
    return {"frames":168,"images_per_variant":COUNT,"camera_ground_pose_trace_identical":True,
            "orbit_degrees":round(a[4],3),"min_paired_pixel_changes":min(counts),
            "max_paired_pixel_changes":max(counts),"changed_frames":sum(v>0 for v in counts)}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("capture_root",type=Path)
    p.add_argument("--asset-only",action="store_true")
    a=p.parse_args()
    d=a.capture_root.resolve(strict=True)
    report=asset_contract(d/"fit-garden",d/"fit-canopy")
    if not a.asset_only:
        output=d/"canopy-proof"
        report["routes"]={x:compare(d,x,output) for x in ("north","south","center")}
        (output/"paired-render.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))


if __name__=="__main__":
    main()
