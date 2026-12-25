#!/usr/bin/env python3
"""Check signed facade assets and real native scene acceptance traces."""
import argparse
import json
import struct
from pathlib import Path

from author_street_facade_finish import (SIGNS,SIDES,texture_tiles,material_finish,sign_asset)
from author_street_surface_finish import unchanged_geometry,decode,blob
from verify_garden_canopy import hashes
from verify_street_surface_finish import orbit_contract

def readable_panels(raw):
    doc,buf=decode(raw)
    part,=(p for p in doc["meshes"][0]["primitives"] if
           doc["materials"][p["material"]]["name"]=="identity_panel")
    def read(key,layout):
        access=doc["accessors"][part["attributes"][key]]
        return list(struct.iter_unpack(layout,blob(doc,buf,access["bufferView"])))
    points,uv=read("POSITION","<fff"),read("TEXCOORD_0","<ff")
    if len(points)!=54 or len(uv)!=54:
        raise ValueError("Expected nine signed two-triangle shopfront panels")
    for i in range(0,len(points),6):
        pos=points[i:i+6];tex=uv[i:i+6]
        xmin,xmax=min(p[0] for p in pos),max(p[0] for p in pos)
        ymin,ymax=min(p[1] for p in pos),max(p[1] for p in pos)
        left={u for (x,_,_),(u,_) in zip(pos,tex) if x==xmin}
        right={u for (x,_,_),(u,_) in zip(pos,tex) if x==xmax}
        lower={v for (_,y,_),(_,v) in zip(pos,tex) if y==ymin}
        upper={v for (_,y,_),(_,v) in zip(pos,tex) if y==ymax}
        if any(len(values)!=1 for values in (left,right,lower,upper)):
            raise ValueError("Unexpected panel UV basis")
        sign=1 if pos[0][2]>0 else -1
        # +X is screen-right when looking toward north (+Z); opposite
        # south-front signs must reverse their world-space UV basis.
        if (next(iter(right))-next(iter(left)))*sign<=0 or next(iter(lower))<=next(iter(upper)):
            raise ValueError("Mirrored or upside-down shop sign")
        if not all(0<u<1 and 0<v<1 for u,v in tex):
            raise ValueError("Atlas UV leaves its interior")
    return len(points)//6

def contract(before,after,atlas,font):
    a,b=map(hashes,(before,after))
    project=json.loads((before/"fate.project.json").read_bytes())
    rp=project["recipe"]
    expected={rp}
    old,new=(json.loads((root/rp).read_bytes()) for root in (before,after))
    overlay=new["static_instances"].pop()
    if (overlay["id"]!=SIGNS or overlay["collision_mode"]!="visual_only" or
        overlay["position_meters"]!=[0,0,0]):
        raise ValueError("New detail must not change collision or placement")
    ods,nds=({i["id"]:i for i in r["static_instances"]} for r in (old,new))
    tiles=texture_tiles(atlas)
    mesh,signs=sign_asset(before,font)
    manifest=SIGNS+"/mesh.asset.json";file=SIGNS+"/mesh.glb"
    if overlay["asset_manifest"]!=manifest or overlay["runtime_sha256"]!=b[file] or (after/file).read_bytes()!=mesh:
        raise ValueError("Sign layer does not match source audit")
    data=json.loads((after/manifest).read_bytes())
    if data["runtime"]["sha256"]!=b[file]:raise ValueError("Unsigned sign mesh")
    if readable_panels(mesh)!=signs:raise ValueError("Unexpected readable shop count")
    for side in SIDES:
        k="original-street-"+side
        path=ods[k]["asset_manifest"]
        d=[json.loads((root/path).read_bytes()) for root in (before,after)]
        fp=(Path(path).parent/d[0]["runtime"]["entry"]).as_posix()
        expected.update((path,fp))
        if (d[0]["runtime"]["sha256"]!=a[fp] or d[1]["runtime"]["sha256"]!=b[fp] or
            ods[k]["runtime_sha256"]!=a[fp] or nds[k]["runtime_sha256"]!=b[fp] or
            d[0]["asset"]["id"]!=d[1]["asset"]["id"]):
            raise ValueError("Unexpected physical asset revision")
        ods[k]["runtime_sha256"]=nds[k]["runtime_sha256"]
        raw=(before/fp).read_bytes();candidate=(after/fp).read_bytes()
        unchanged_geometry(raw,candidate)
        if material_finish(raw,tiles)!=candidate:raise ValueError("Unplanned material change")
    if old!=new:raise ValueError("Original scene or instances changed")
    if set(a)-set(b) or set(b)-set(a)!={file,manifest} or {k for k in a if a[k]!=b[k]}!=expected:
        raise ValueError("Unrelated file changed")
    return {"updated_existing_files":len(expected),"unchanged_previous_files":len(a)-len(expected),
            "new_visual_only_assets":1,"authored_shop_signs":signs,"previous_geometry_and_placement_exact":True}

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for n in ("before","after","atlas","font","proof"):p.add_argument(n,type=Path)
    p.add_argument("--asset-only",action="store_true")
    a=p.parse_args()
    result=contract(a.before.resolve(),a.after.resolve(),a.atlas,a.font)
    if not a.asset_only:
        result["orbit"]=orbit_contract(a.proof.resolve(),("previous","facade finish"),"facade-orbit-pair.png")
    print(json.dumps(result,indent=2))
