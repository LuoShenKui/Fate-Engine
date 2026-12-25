#!/usr/bin/env python3
"""Add simple native collision/navigation support under the station's walkable art."""
import argparse
import json
from pathlib import Path
import shutil
import struct

from author_street_crossings import ASSET_ID as JUNCTION_ID
from author_street_shop_rows import Mesh, digest, write_json

ASSET_ID = "original-station-walkable-support"
# Three simple, non-overlapping top surfaces. Outer portions of the visual
# cross street and the garden entrance are not in this station route.
SURFACES=(
    (14.00,16.53,2.63,11.50,-.151),
    (14.00,16.53,-11.50,-2.63,-.151),
    (16.53,18.60,-11.50,11.50,.049),
)


def support_glb():
    return walkable_glb("Station Collision and Navigation Support", SURFACES)


def walkable_glb(name, surfaces, visible=()):
    mesh=Mesh(1)
    for l,r,n,s,top in surfaces:
        mesh.box(l,top-.28,n,r-l,.28,s-n,"ivory")
    for box in visible:
        mesh.box(*box)
    raw=mesh.glb(name)
    size=struct.unpack_from("<I",raw,12)[0]
    doc=json.loads(raw[20:20+size])
    for m in doc["materials"]:
        if m["name"] != "ivory":
            continue
        # The library's ordinary blend material deliberately has zero coverage.
        # The original visual art supplies all visible surfaces, while the
        # signed Recipe separately allows this simple mesh to support agents.
        m["alphaMode"]="BLEND"
        m["pbrMetallicRoughness"]["baseColorFactor"]=[1,1,1,0]
    doc=json.dumps(doc,separators=(",",":")).encode()
    doc+=b" "*(-len(doc)%4)
    rest=raw[20+size:]
    return (struct.pack("<4sII",b"glTF",2,20+len(doc)+len(rest))+
            struct.pack("<I4s",len(doc),b"JSON")+doc+rest)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path)
    p.add_argument("out",type=Path)
    a=p.parse_args()
    source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source):
        p.error("create a separate project")
    project=json.loads((source/"fate.project.json").read_bytes())
    route=Path(project["recipe"])
    if route.name!=str(route):
        p.error("expected the local Recipe")
    recipe=json.loads((source/route).read_bytes())
    instances=recipe["static_instances"]
    if (recipe["name"]!="Authored Street" or recipe["steps"] or
            not any(i["id"]==JUNCTION_ID and i["collision_mode"]=="visual_only" for i in instances) or
            any(i["id"]==ASSET_ID for i in instances)):
        p.error("expected the signed station/garden artwork, without support")
    raw=support_glb()
    fingerprint=digest(raw)
    shutil.copytree(source,out)
    asset=out/ASSET_ID
    asset.mkdir()
    (asset/"mesh.glb").write_bytes(raw)
    write_json(asset/"mesh.asset.json",{
        "asset":{"id":"fate.scene."+ASSET_ID,"version":"0.1.0","name":"Station Walkable Support","type":"SceneAsset"},
        "semantic":{"category":"environment","subtype":"static_mesh","tags":["original-street","walkable-support"]},
        "runtime":{"format":"glb","entry":"mesh.glb","sha256":fingerprint},
        "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
        "dependencies":[],
        "provenance":{"author":"Fate Engine project","source":"native/tools/author_station_support.py"},
        "license":{"id":"CC0-1.0","commercial_use":True,"redistribution":True,
                   "derivatives":True,"attribution":"not_required"}})
    instances.append({"id":ASSET_ID,"asset_manifest":f"{ASSET_ID}/mesh.asset.json",
        "runtime_sha256":fingerprint,"position_meters":[0,0,0],"collision_mode":"mesh",
        "collision_partition":True})
    write_json(out/route,recipe)


if __name__=="__main__":
    main()
