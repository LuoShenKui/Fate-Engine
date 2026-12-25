#!/usr/bin/env python3
"""Verify isolated surface-only asset revision and actual native orbit traces."""
import argparse
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw
from author_street_shop_rows import original_asphalt
from author_street_surface_finish import (ROAD_IDS,ROW_IDS,painted_asphalt,sidewalk_atlas,
                                          road,sidewalk,unchanged_geometry)
from verify_garden_canopy import hashes
from verify_street_camera import measure,rows
from review_street_morph_sequence import COUNT,FIRST,H,W,curve

def asset_contract(before,after):
    a,b=map(hashes,(before,after))
    project=json.loads((before/"fate.project.json").read_bytes())
    recipe_path=project["recipe"]
    old,new=(json.loads((root/recipe_path).read_bytes()) for root in (before,after))
    oi,ni=({i["id"]:i for i in r["static_instances"]} for r in (old,new))
    expected={recipe_path}
    original,_,_=original_asphalt(before,project)
    asphalt=painted_asphalt(original)
    atlas=sidewalk_atlas()
    for key,path in [("base",project["asset_manifest"]),*((key,oi[key]["asset_manifest"]) for key in ROAD_IDS+ROW_IDS)]:
        data=[json.loads((root/path).read_bytes()) for root in (before,after)]
        file=(Path(path).parent/data[0]["runtime"]["entry"]).as_posix()
        expected.update((path,file))
        if data[0]["runtime"]["sha256"]!=a[file] or data[1]["runtime"]["sha256"]!=b[file]:
            raise ValueError("Asset revision not signed")
        if data[1]["asset"]["id"]!=data[0]["asset"]["id"]:
            raise ValueError("Asset identity changed")
        if key!="base":
            if oi[key]["runtime_sha256"]!=a[file] or ni[key]["runtime_sha256"]!=b[file]:
                raise ValueError("Recipe revision not signed")
            oi[key]["runtime_sha256"]=ni[key]["runtime_sha256"]
        raw=(before/file).read_bytes()
        final=(after/file).read_bytes()
        unchanged_geometry(raw,final)
        exact=sidewalk(raw,atlas) if key in ROW_IDS else road(raw,original,asphalt)
        if final!=exact: raise ValueError("Changed data other than planned surface art")
    if old!=new: raise ValueError("Recipe/collision mode/placement changed")
    if a.keys()!=b.keys() or {x for x in a if a[x]!=b[x]}!=expected:
        raise ValueError("Unrelated project asset changed")
    return {"revised_files":len(expected),"unchanged_files":len(a)-len(expected),
            "geometry_and_placement_exact":True,"asphalt_texture_sha256":sha256(asphalt).hexdigest(),
            "sidewalk_atlas_sha256":sha256(atlas).hexdigest()}

def orbit_contract(proof,labels_text=("previous","surface finish"),out_name="surface-orbit-pair.png"):
    logs=[(proof/f"{name}-orbit.log").read_text() for name in ("idle","surface")]
    if not all("Doorless project smoke: 168 runtime frames" in l for l in logs):
        raise ValueError("Native orbit incomplete")
    for label,width in (("Sole",20),("StreetCamera",8)):
        if rows(logs[0],label,width)!=rows(logs[1],label,width):
            raise ValueError(f"Changed {label} trace")
    camera=rows(logs[0],"StreetCamera",8)
    sole=rows(logs[0],"Sole",20)
    result=measure(camera,sole,True,False)
    read_pixels=lambda l:[line.split(",")[1:] for line in l.splitlines() if line.startswith("StreetCameraMorphPixels,")]
    traces=list(map(read_pixels,logs))
    if any([int(f[0]) for f in trace]!=list(range(FIRST,FIRST+COUNT)) for trace in traces):
        raise ValueError("Missing native pixel frames")
    select=(24,57,89,116)
    menu=Image.new("RGB",(W*len(select),2*(H+22)),"#222222")
    labels=ImageDraw.Draw(menu)
    lut=[curve(i) for i in range(256)]*3
    changed=[]
    with (proof/"idle-pixels/enabled.rgba").open("rb") as a,(proof/"surface-pixels/enabled.rgba").open("rb") as b:
        for p,q in zip(*traces,strict=True):
            raw=(a.read(W*H*4),b.read(W*H*4))
            if [sha256(x).hexdigest() for x in raw]!=[p[1],q[1]]:
                raise ValueError("Native frame digest mismatch")
            imgs=[Image.frombytes("RGBA",(W,H),x).convert("RGB") for x in raw]
            channels=ImageChops.difference(*imgs).point(([0]+[255]*255)*3).split()
            changed.append(ImageChops.lighter(ImageChops.lighter(*channels[:2]),channels[2]).histogram()[255])
            frame=int(p[0])
            if frame in select:
                x=W*select.index(frame)
                for i,img in enumerate(imgs):
                    y=i*(H+22);labels.text((x+8,y+3),f"{labels_text[i]} / {frame}",fill="white")
                    menu.paste(img.point(lut),(x,y+22))
        if a.read(1) or b.read(1): raise ValueError("Extra pixel data")
    if max(changed)<1000 or sum(x>0 for x in changed)<24:
        raise ValueError("No visible surface improvement across the actual orbit")
    menu.save(proof/out_name)
    return dict(result,frames=168,pixel_frames=COUNT,changed_frames=sum(x>0 for x in changed),
                max_changed_pixels=max(changed),camera_root_sole_and_cadence_exact=True)

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for arg in ("source","candidate","proof"):p.add_argument(arg,type=Path)
    p.add_argument("--asset-only",action="store_true")
    a=p.parse_args()
    result=asset_contract(a.source.resolve(),a.candidate.resolve())
    if not a.asset_only: result["orbit"]=orbit_contract(a.proof.resolve())
    print(json.dumps(result,indent=2))
