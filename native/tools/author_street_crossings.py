#!/usr/bin/env python3
"""Stage original station/garden junction art without changing the center route."""
import argparse
import json
from pathlib import Path
import shutil

from author_street_day_sky import ASSET_ID as SKY_ID
from author_street_shop_rows import Mesh, PALETTE, digest, original_asphalt, write_json

ASSET_ID = "original-street-crossings"
COLOR = {
    "street_verge":"a49f91", "station_stone":"c4b9a4", "garden_stone":"bcbbae",
    "cut_granite":"aaa491", "warm_stone":"cbbda7", "paver_joint":"b7af9e",
    "road_ink":"d0cbb8", "road_faded":"b9b3a4", "grate":"776e64",
    "pedestrian_tile":"c2a575",
}


def floor(mesh,x0,x1,z0,z1,y,paint,*,split=False):
    if not(x0<x1 and z0<z1 and (x0>=14 or x1<=-14)):
        raise ValueError("Crossing skin overlaps the protected central street")
    mesh.box(x0,y-.013,z0,x1-x0,.013,z1-z0,paint,split_z=split)


def roadway(mesh,l,r,extent):
    # Split at z=0 to preserve the original x/3,-abs(z)/3 pattern exactly.
    # Paint layer is 4 mm above the existing road and gutters to avoid Z-fighting.
    floor(mesh,l,r,-extent,extent,-.146,"asphalt",split=True)


def curb(mesh,x,r,z0,z1,edge,top=.098):
    floor(mesh,x,r,z0,z1,top,edge)
    for j in range(round((z1-z0)/.52)):
        z=z0+(j+1)*.52-.020
        if z<z1-.028:
            floor(mesh,x+.01,r-.01,z,z+.033,top+.007,"paver_joint")


def plaza(mesh,x0,x1,z0,z1,y,tone):
    floor(mesh,x0,x1,z0,z1,y,"paver_joint")
    # Planar flagstones with broad gaps in the base, not hairline, overlay
    # geometry. This avoids sub-pixel speckle at the normal approach camera.
    size=.84
    half_joint=.020
    origin=x0+.035
    col=0
    while origin<x1-.05:
        right=min(x1-.035,origin+size)
        z=z0-(.5*size if col%2 else 0.)
        row=0
        while z<z1-.035:
            low=max(z0+.035,z+half_joint)
            high=min(z1-.035,z+size-half_joint)
            if high-low>.055 and right-origin>.065:
                color="warm_stone" if tone=="station_stone" and (col+3*row)%7==0 else tone
                floor(mesh,origin+half_joint,right-half_joint,low,high,y+.010,color)
            z+=size
            row+=1
        origin+=size
        col+=1


def zebra(mesh, x, stripes, z_start, z_stop):
    # Shoulder-to-shoulder bars from camera-facing side, broken by subtle tint variation.
    for i in range(stripes):
        a=x+i*.38
        floor(mesh,a,a+.22,z_start,z_stop,-.141,
              "road_faded" if i in (0,stripes-1) else "road_ink")


def junction(texture):
    PALETTE.update(COLOR)
    m=Mesh(1)
    # A wide, calm verge beneath each street end closes the old sky-colored
    # gaps between the separate sidewalk, road and station/garden meshes.
    floor(m,14.001,31.2,-16.0,16.0,-.193,"street_verge")
    floor(m,-31.2,-14.001,-16.0,16.0,-.193,"street_verge")
    roadway(m,14.001,16.52,15.9)
    roadway(m,-17.74,-14.001,15.9)
    # West Garden and East Station use the same kit but not the same pattern.
    plaza(m,16.53,18.69,-11.6,11.6,.052,"station_stone")
    plaza(m,18.69,22.64,-13.0,13.0,.038,"station_stone")
    plaza(m,-20.38,-17.77,-10.9,10.9,.080,"garden_stone")
    curb(m,16.51,16.68,-11.6,-1.08,"cut_granite",top=.061)
    curb(m,16.51,16.68,1.08,11.6,"cut_granite",top=.061)
    curb(m,-17.94,-17.74,-10.9,-1.08,"cut_granite",top=.091)
    curb(m,-17.94,-17.74,1.08,10.9,"cut_granite",top=.091)
    # Paver bands at the crossing arrival, some paving darkened at drains.
    for x0,x1,y in [(16.68,17.03,.057),(-18.29,-17.94,.086)]:
        floor(m,x0,x1,-1.1,1.1,y,"pedestrian_tile")
        for z in (-3.15,3.15):
            floor(m,x0+.015,x1-.015,z-.21,z+.21,y,"grate")
            for i in range(5):
                floor(m,x0+.018,x1-.018,z-.16+i*.071,z-.146+i*.071,y+.002,"cut_granite")
    # Mark crossings in the *side road* outside the authored locomotion slice.
    for z0,z1 in [(-3.92,-2.94),(2.94,3.92)]:
        zebra(m,14.22,6,z0,z1)
    for z0,z1 in [(-3.96,-2.96),(2.96,3.96)]:
        zebra(m,-17.47,8,z0,z1)
    # Footway returns from the existing street corner. Visually clear
    # separation from the carriageway, without introducing an invisible step.
    for z0,z1 in [(-13.0,-4.12),(4.12,13.0)]:
        curb(m,14.0,14.15,z0,z1,"cut_granite",top=.055)
        curb(m,-14.15,-14.0,z0,z1,"cut_granite",top=.055)
    for z0,z1 in [(-2.60,-1.67),(1.67,2.60)]:
        floor(m,14.11,14.185,z0,z1,-.141,"road_faded")
        floor(m,-14.185,-14.11,z0,z1,-.141,"road_faded")
    return m.glb("Station and Garden Junctions",asphalt=texture)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path)
    p.add_argument("out",type=Path)
    a=p.parse_args()
    source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source):
        p.error("new directory outside the project required")
    project=json.loads((source/"fate.project.json").read_bytes())
    recipe_path=Path(project["recipe"])
    if recipe_path.name != str(recipe_path):
        p.error("expected a local street Recipe")
    recipe=json.loads((source/recipe_path).read_bytes())
    if (recipe["name"]!="Authored Street" or recipe["steps"] or
            not any(i["id"]==SKY_ID and i.get("presentation_background")
                    for i in recipe["static_instances"]) or
            any(i["id"]==ASSET_ID for i in recipe["static_instances"])):
        p.error("requires the original native sky street without a crossing layer")
    texture,provenance,license=original_asphalt(source,project)
    raw=junction(texture)
    fingerprint=digest(raw)
    shutil.copytree(source,out)
    asset=out/ASSET_ID
    asset.mkdir()
    (asset/"mesh.glb").write_bytes(raw)
    write_json(asset/"mesh.asset.json",{
        "asset":{"id":"fate.scene."+ASSET_ID,"version":"0.1.0","name":"Station and Garden Junctions","type":"SceneAsset"},
        "semantic":{"category":"environment","subtype":"static_mesh","tags":["original-street","junctions"]},
        "runtime":{"format":"glb","entry":"mesh.glb","sha256":fingerprint},
        "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
        "dependencies":[],
        "provenance":provenance|{"author":"Quaternius (asphalt texture); Fate Engine (paving geometry)"},
        "license":license})
    recipe["static_instances"].append({"id":ASSET_ID,"asset_manifest":f"{ASSET_ID}/mesh.asset.json",
        "runtime_sha256":fingerprint,"position_meters":[0,0,0],"collision_mode":"visual_only"})
    write_json(out/recipe_path,recipe)


if __name__=="__main__":
    main()
