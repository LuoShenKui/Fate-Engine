#!/usr/bin/env python3
"""Trade the west-garden blockout foliage for a painted native canopy layer."""
import argparse
import json
from math import cos, pi, sin
from pathlib import Path
import shutil
import struct

from author_garden_support import ASSET_ID as SUPPORT
from author_street_shop_rows import Mesh, PALETTE, digest, write_json

ROAD = "original-street-road"
CANOPY = "original-garden-painted-canopy"
COLORS = {
    "canopy_deep": "344d4e", "canopy_dark": "446052", "canopy_olive": "607452",
    "canopy_green": "748951", "canopy_light": "92a062", "canopy_top":"a8af70",
    "garden_bark_dark":"574e43", "garden_bark_light":"80745e",
}


def hidden_shrubs(blob):
    magic, version, length, json_length, kind = struct.unpack_from("<4sIII4s", blob)
    if (magic, version, length, kind) != (b"glTF", 2, len(blob), b"JSON"):
        raise ValueError("Expected native binary glTF")
    doc = json.loads(blob[20:20+json_length])
    shrubs = [m for m in doc["materials"] if m["name"] == "shrub"]
    if len(shrubs) != 1 or shrubs[0].get("alphaMode", "OPAQUE") != "OPAQUE":
        raise ValueError("Expected the single original opaque shrub material")
    target=doc["materials"].index(shrubs[0])
    bounds=[doc["accessors"][part["attributes"]["POSITION"]]
            for node in doc["meshes"] for part in node["primitives"] if part.get("material")==target]
    if not bounds or any(a["max"][0]>-19.6 or a["min"][2]<-7.0 or a["max"][2]>7.0 for a in bounds):
        raise ValueError("Refusing to hide foliage outside the west garden blockout")
    shrubs[0]["alphaMode"] = "BLEND"
    shrubs[0]["pbrMetallicRoughness"]["baseColorFactor"][3] = 0
    revised = json.dumps(doc, separators=(",", ":")).encode()
    revised += b" " * (-len(revised) % 4)
    # Retain all vertex/index/UV bytes and accessor/primitive order. This
    # preserves geometry, collision partitions and camera obstruction.
    remainder = blob[20+json_length:]
    return (struct.pack("<4sIII4s", magic, version, 20+len(revised)+len(remainder),
                        len(revised), kind) + revised + remainder)


def lobe(mesh, center, scale, seed):
    """Asymmetric chroma bands follow the lobe, not the orbiting camera."""
    x,y,z = center
    sx,sy,sz = scale
    points = [(x,y+sy,z)]
    count = 9
    for row, latitude in enumerate((.57,1.03,1.50,1.98,2.47)):
        for col in range(count):
            angle = 2*pi*col/count + seed + .19*(row%2)
            spread = 1 + .15*sin(3*angle+1.7*seed) + .07*cos(5*angle-1.1*row)
            points.append((x+sx*sin(latitude)*cos(angle)*spread,
                           y+sy*(cos(latitude)+.10*sin(2*angle+row)),
                           z+sz*sin(latitude)*sin(angle)*spread))
    points.append((x+.11*sx,y-sy,z-.06*sz))
    levels = tuple(COLORS)[:6]
    idx = lambda row,col: 1+row*count+col%count
    for row in range(6):
        for col in range(count):
            a=2*pi*(col+.5)/count+seed
            band=round(4.5-.82*row+.85*cos(a+.56)+.37*sin(2*a+.9*row+seed))
            color=levels[max(0,min(5,band))]
            if row==0:
                f=(0,idx(0,col),idx(0,col+1))
            elif row==5:
                f=(idx(4,col),len(points)-1,idx(4,col+1))
            else:
                f=(idx(row-1,col),idx(row,col),idx(row,col+1),idx(row-1,col+1))
            mesh.solid(points,[f],color)


def branch(mesh, x,z,y0,y1,dx,dz):
    ring = [(cos(i*pi/3),sin(i*pi/3)) for i in range(6)]
    verts = [(x+cx*.10,y0,z+cz*.10) for cx,cz in ring] + [
        (x+dx+cx*.045,y1,z+dz+cz*.045) for cx,cz in ring]
    for i in range(6):
        j=(i+1)%6
        mesh.solid(verts,[(i,j,j+6,i+6)],"garden_bark_light" if i in (0,1) else "garden_bark_dark")


def canopy_glb():
    PALETTE.update(COLORS)
    mesh=Mesh(1)
    # Shape each tree/hedge group separately so that gaps survive in profile.
    for i,(z,peak,bulk) in enumerate((
            (-4.85,2.73,.98),(-2.96,3.02,1.04),(-1.28,2.64,.90),
            (.80,3.10,1.04),(2.58,2.76,.96),(4.68,2.96,1.06))):
        x=-21.20-.16*(i%2)
        branch(mesh,x,z,.82,peak-.08,-.12,.15)
        for j,(dx,dy,dz,sx,sy,sz) in enumerate((
                (-.18,.08,0.,.77,.59,.75),(-.08,-.31,-.48,.74,.43,.65),
                (.27,-.38,.18,.62,.45,.70),(-.20,-.35,.55,.66,.45,.58),
                (.03,.20,.29,.51,.49,.57))):
            lobe(mesh,(x+dx,peak+dy,z+dz),(sx*bulk,sy,sz*bulk),.26+.63*i+1.19*j)
        # Perimeter hedge clusters sit behind the masonry cap. They give
        # the low follow camera a middle band between wall and high crown.
        for j,(dz,radius) in enumerate(((-.39,.55),(.16,.64),(.49,.44))):
            lobe(mesh,(-20.94-.05*(j%2),1.71+.11*((i+j)%3),z+dz),
                 (.49+.07*(i%2),.47+.07*((i+2*j)%3),radius),.8+i*.59+j)
    return mesh.glb("Painted Garden Canopy")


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
    by_id={i["id"]:i for i in instances}
    road=by_id.get(ROAD,{})
    if (recipe["name"]!="Authored Street" or recipe["steps"] or
        by_id.get(SUPPORT,{}).get("collision_partition") is not True or
        road.get("asset_manifest")!=f"{ROAD}/mesh.asset.json" or
        road.get("collision_mode","mesh")!="mesh" or CANOPY in by_id):
        p.error("expected the verified garden project with the original road")
    original=(source/ROAD/"mesh.glb").read_bytes()
    manifest=json.loads((source/ROAD/"mesh.asset.json").read_bytes())
    if not digest(original)==road["runtime_sha256"]==manifest["runtime"]["sha256"]:
        p.error("road source signature mismatch")
    revised=hidden_shrubs(original)
    foliage=canopy_glb()
    fingerprint=digest(foliage)
    shutil.copytree(source,out)
    (out/ROAD/"mesh.glb").write_bytes(revised)
    road["runtime_sha256"]=manifest["runtime"]["sha256"]=digest(revised)
    write_json(out/ROAD/"mesh.asset.json",manifest)
    asset=out/CANOPY
    asset.mkdir()
    (asset/"mesh.glb").write_bytes(foliage)
    write_json(asset/"mesh.asset.json",{
        "asset":{"id":"fate.scene."+CANOPY,"version":"0.1.0","name":"Painted Garden Canopy","type":"SceneAsset"},
        "semantic":{"category":"environment","subtype":"static_mesh","tags":["original-street","garden","painted-canopy"]},
        "runtime":{"format":"glb","entry":"mesh.glb","sha256":fingerprint},
        "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
        "dependencies":[],
        "provenance":{"author":"Fate Engine project","source":"native/tools/author_garden_canopy.py"},
        "license":{"id":"CC0-1.0","commercial_use":True,"redistribution":True,"derivatives":True,
                   "attribution":"not_required"}})
    instances.append({"id":CANOPY,"asset_manifest":f"{CANOPY}/mesh.asset.json","runtime_sha256":fingerprint,
                      "position_meters":[0,0,0],"collision_mode":"visual_only"})
    write_json(out/route,recipe)


if __name__=="__main__":
    main()
