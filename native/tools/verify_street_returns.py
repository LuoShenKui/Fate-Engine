#!/usr/bin/env python3
"""Prove authored west wall isolation, UV binding and in-motion native appearance."""
import argparse
from io import BytesIO
import json
from pathlib import Path
import struct

from PIL import Image
from author_street_returns import ASSET_ID, WALLS, FRONTS, COLS, ROWS, TW, TH, host_wall
from verify_garden_canopy import hashes, compare


def asset_contract(before,after):
    a,b=hashes(before),hashes(after)
    asset=ASSET_ID+"/mesh.glb"
    manifest=ASSET_ID+"/mesh.asset.json"
    if set(a)-set(b) or set(b)-set(a)!={asset,manifest} or {k for k in a if a[k]!=b[k]}!={"scene.recipe.json"}:
        raise ValueError("Candidate must add only the signed return layer, without touching any existing asset")
    r,t=(json.loads((root/"scene.recipe.json").read_bytes()) for root in (before,after))
    extra=t["static_instances"].pop()
    if (r!=t or extra.get("id")!=ASSET_ID or extra.get("runtime_sha256")!=b[asset] or
        extra.get("collision_mode")!="visual_only" or extra.get("position_meters")!=[0,0,0]):
        raise ValueError("Original physical instances and scene controls must remain exact")
    raw=(after/asset).read_bytes()
    n=struct.unpack_from("<I",raw,12)[0]
    doc,blob=json.loads(raw[20:20+n]),raw[28+n:]
    if len(doc["materials"])!=1 or len(doc["meshes"][0]["primitives"])!=1 or len(doc["images"])!=1:
        raise ValueError("Expected one shared baked side elevation atlas")
    mat=doc["materials"][0]["pbrMetallicRoughness"]
    if mat["baseColorTexture"]!={"index":0} or mat["baseColorFactor"]!=[1,1,1,1]:
        raise ValueError("Texture not bound as authored albedo")
    part=doc["meshes"][0]["primitives"][0]
    def data(i,layout):
        acc=doc["accessors"][i]
        view=doc["bufferViews"][acc["bufferView"]]
        return list(struct.iter_unpack(layout,blob[view["byteOffset"]:view["byteOffset"]+view["byteLength"]]))
    pos=data(part["attributes"]["POSITION"],"<fff")
    uv=data(part["attributes"]["TEXCOORD_0"],"<ff")
    if len(pos)!=6*len(WALLS+FRONTS) or len(uv)!=len(pos):
        raise ValueError("Expected six two-triangle wall faces")
    for i,wall in enumerate(WALLS+FRONTS):
        front=i>=len(WALLS)
        host_wall(before,wall,front)
        side,plane,y0,y1,a0,a1,_=wall
        outward=.012 if front and side=="south" else -.012
        for x,y,z in pos[6*i:6*i+6]:
            const,along=(z,x) if front else (x,z)
            if abs(const-(plane+outward))>2e-5 or not y0<y<y1 or not a0<along<a1:
                raise ValueError("Paint plane is detached from or extends beyond its original wall")
        for u,v in uv[6*i:6*i+6]:
            if not (i%COLS)/COLS<u<(i%COLS+1)/COLS or not (i//COLS)/ROWS<v<(i//COLS+1)/ROWS:
                raise ValueError("UV leaks into adjacent side elevation")
    png=doc["bufferViews"][doc["images"][0]["bufferView"]]
    with Image.open(BytesIO(blob[png["byteOffset"]:png["byteOffset"]+png["byteLength"]])) as im:
        if im.mode!="RGB" or im.size!=(COLS*TW,ROWS*TH):
            raise ValueError("Wrong side-elevation atlas format")
    return {"unchanged_previous_files":len(a)-1,"new_asset_sha256":b[asset],"wall_planes":len(WALLS+FRONTS),
            "previous_geometry_and_recipes_unchanged":True,"texture_size":[COLS*TW,ROWS*TH]}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("capture_root",type=Path)
    p.add_argument("--asset-only",action="store_true")
    a=p.parse_args()
    root=a.capture_root.resolve(strict=True)
    report=asset_contract(root/"fit-canopy",root/"fit-returns")
    if not a.asset_only:
        proof=root/"returns-proof"
        report["routes"]={x:compare(root,x,proof,("fit-canopy","fit-returns"),
                                     ("bare sides","painted returns"),"returns-proof")
                          for x in ("north","south","center")}
        (proof/"paired-render.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))


if __name__=="__main__":
    main()
