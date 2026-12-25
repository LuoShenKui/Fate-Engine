#!/usr/bin/env python3
"""Verify the native station art revision, closed entrance and actual orbit."""
import argparse
import json
import struct
from pathlib import Path

from author_street_station_finish import DEPTH,END_LAYER,station_materials,street_end_layer
from author_street_facade_finish import texture_tiles
from author_street_surface_finish import unchanged_geometry,decode,blob
from verify_garden_canopy import hashes
from verify_street_surface_finish import orbit_contract
from verify_street_camera import rows

def station_signs(raw,count):
    doc,buf=decode(raw)
    part,=(p for p in doc["meshes"][0]["primitives"] if doc["materials"][p["material"]]["name"]=="street_end_art")
    def get(key,layout):
        a=doc["accessors"][part["attributes"][key]]
        return list(struct.iter_unpack(layout,blob(doc,buf,a["bufferView"])))
    points,uv=get("POSITION","<fff"),get("TEXCOORD_0","<ff")
    if len(points)!=(count+3)*6 or len(uv)!=len(points):
        raise ValueError("Expected skyline panels and three distinct station signs")
    for i in range(count*6,len(points),6):
        p=points[i:i+6];v=uv[i:i+6]
        zlo,zhi=min(z for _,_,z in p),max(z for _,_,z in p)
        ylo,yhi=min(y for _,y,_ in p),max(y for _,y,_ in p)
        left={u for (_,_,z),(u,_) in zip(p,v) if z==zhi}
        right={u for (_,_,z),(u,_) in zip(p,v) if z==zlo}
        top={vv for (_,y,_),(_,vv) in zip(p,v) if y==yhi}
        bottom={vv for (_,y,_),(_,vv) in zip(p,v) if y==ylo}
        if (any(len(q)!=1 for q in (left,right,top,bottom)) or next(iter(right))<=next(iter(left))
            or next(iter(bottom))<=next(iter(top))):
            raise ValueError("Mirrored or upside-down west-facing station sign")
    return 3

def asset_contract(before,after,atlas,font):
    a,b=map(hashes,(before,after))
    project=json.loads((before/"fate.project.json").read_bytes())
    rp=project["recipe"]
    old,new=(json.loads((root/rp).read_bytes()) for root in (before,after))
    info=new["static_instances"].pop()
    path=END_LAYER+"/mesh.asset.json";mesh=END_LAYER+"/mesh.glb"
    if (info["id"]!=END_LAYER or info["asset_manifest"]!=path or info["collision_mode"]!="visual_only" or
        info["position_meters"]!=[0,0,0] or info["runtime_sha256"]!=b[mesh]):
        raise ValueError("New station art must not add collision or change placement")
    manifest=json.loads((after/path).read_bytes())
    if manifest["runtime"]["sha256"]!=b[mesh]:raise ValueError("Unsigned station art")
    expected_raw,count=street_end_layer(before,font)
    if (after/mesh).read_bytes()!=expected_raw:raise ValueError("Unplanned elevation geometry")
    s=station_signs(expected_raw,count)
    oi,ni=(next(i for i in r["static_instances"] if i["id"]==DEPTH) for r in (old,new))
    depmf=oi["asset_manifest"]
    manifests=[json.loads((root/depmf).read_bytes()) for root in (before,after)]
    depmesh=(Path(depmf).parent/manifests[0]["runtime"]["entry"]).as_posix()
    if (oi["runtime_sha256"]!=a[depmesh] or ni["runtime_sha256"]!=b[depmesh] or
        manifests[0]["runtime"]["sha256"]!=a[depmesh] or manifests[1]["runtime"]["sha256"]!=b[depmesh] or
        manifests[0]["asset"]["id"]!=manifests[1]["asset"]["id"]):
        raise ValueError("Station material revision not signed")
    oi["runtime_sha256"]=ni["runtime_sha256"]
    if old!=new:raise ValueError("Original scene/physics/instances changed")
    raw=(before/depmesh).read_bytes();final=(after/depmesh).read_bytes()
    unchanged_geometry(raw,final)
    if station_materials(raw,texture_tiles(atlas))!=final:raise ValueError("Unplanned station material revision")
    expected={rp,depmf,depmesh}
    if set(a)-set(b) or set(b)-set(a)!={mesh,path} or {k for k in a if a[k]!=b[k]}!=expected:
        raise ValueError("Unrelated project data changed")
    return {"revised_existing_files":len(expected),"unchanged_previous_files":len(a)-len(expected),
            "new_visual_only_assets":1,"skyline_panels":count,"station_signs":s,
            "original_geometry_and_placement_exact":True}

def closed_contract(proof):
    logs=[(proof/f"closed-{side}.log").read_text() for side in ("old","new")]
    if not all("Doorless project smoke: 168 runtime frames" in l for l in logs):
        raise ValueError("Station approach probe not complete")
    sole=[rows(l,"Sole",20) for l in logs]
    cam=[rows(l,"StreetCamera",8) for l in logs]
    if sole[0]!=sole[1] or cam[0]!=cam[1]:
        raise ValueError("Changed actual station collision trace")
    r=sole[1]
    # Start on existing plaza support with eastward input 12..143.
    # The accepted existing wall stops the actual player about 18.27 m.
    peak=max(v[5] for v in r)
    if not (18.1<peak<18.5 and abs(r[0][5]-16.8)<.02 and
            all(v[2]==1 for v in r[12:]) and
            max(abs(v[3]) for v in r[90:130])<.01):
        raise ValueError("Entrance failed to stop player under sustained input")
    return {"frames_per_run":168,"max_player_x_m":peak,"grounded_frames_after_settle":156,
            "sustained_input_stopped_at_closed_entrance":True,"exact_camera_pose_grounded_trace":True}

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for n in ("before","after","atlas","font","proof"):p.add_argument(n,type=Path)
    p.add_argument("--asset-only",action="store_true")
    a=p.parse_args()
    result=asset_contract(a.before.resolve(),a.after.resolve(),a.atlas,a.font)
    if not a.asset_only:
        result["orbit"]=orbit_contract(a.proof.resolve(),("previous","station/skyline finish"),"station-orbit-pair.png")
        result["closed_entrance"]=closed_contract(a.proof.resolve())
    print(json.dumps(result,indent=2))
