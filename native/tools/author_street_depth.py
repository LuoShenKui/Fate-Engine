#!/usr/bin/env python3
"""Add editable CC0 background art to the original painted Fate street."""
import argparse
import math
import json
from pathlib import Path
import shutil

from author_street_shop_rows import Mesh, PALETTE, digest, write_json

ASSET_ID = "original-street-depth"
COLORS = {
    "station_warm": "d8c5a9", "station_edge": "b2a18e", "station_plinth": "9d9b92",
    "station_ink": "525b62", "station_wood": "886754", "station_glass": "79929b",
    "station_lit": "b0bcbc", "station_tile": "697d83", "station_arch": "d1b79b",
    "canopy_ink": "5e7466", "canopy_mid": "79927c", "canopy_light": "94a587",
    "bark": "716f63", "foot_ink": "8a8880",
    "mist_rose": "b5a7a9", "mist_gray": "a1a9b3", "mist_roof": "8896a2",
    "distant_cream": "bec0b5", "distant_nook": "929fa7",
}


def oval(mesh, xyz, dimensions, color, phase=0):
    """Low-poly foliage, irregular but deterministic, extending beyond the existing wall."""
    n = 9
    x,y,z = xyz
    a,b,c = dimensions
    v = [(x,y-b,z)]
    for level,radius in ((-.59,.73),(.14,1.),(.68,.65)):
        for i in range(n):
            turn = 2*math.pi*(i+phase)/n
            noise = 1 + .08*math.sin(5*turn+3*level)
            v.append((x+a*radius*noise*math.cos(turn),y+b*level,z+c*radius*noise*math.sin(turn)))
    v.append((x+.11*a,y+b,z))
    faces = []
    for i in range(n):
        j = (i+1)%n
        faces.extend([(0,1+i,1+j), (1+i,1+j,1+n+j,1+n+i),
                      (1+n+i,1+n+j,1+2*n+j,1+2*n+i), (1+2*n+i,1+2*n+j,len(v)-1)])
    mesh.solid(v,faces,color)


def station(m):
    def front(z,y,w,h,color,layer=0):
        x = 18.52 - layer*.04
        m.box(x,y,z,.037,h,w,color)

    # Existing approach collision block stays put. Clad the visible side;
    # a darker plinth and offset rails make the entrance read at distance.
    front(-4.86,.065,9.72,3.78,"station_warm")
    front(-4.89,.075,9.78,.38,"station_plinth",1)
    front(-4.94,2.48,9.88,.10,"station_wood",1)
    front(-4.98,3.57,9.96,.17,"station_edge",1)
    front(-4.94,3.74,9.88,.10,"station_ink",2)
    front(-4.15,.54,1.32,1.66,"station_ink",1)
    front(2.86,.54,1.32,1.66,"station_ink",1)
    for z in (-4.08,2.93):
        front(z,.62,1.18,1.49,"station_glass",2)
        front(z,.60,1.19,.080,"station_edge",3)
        front(z,1.92,1.17,.10,"station_lit",3)
        front(z+.57,.62,.055,1.44,"station_ink",4)
    for z in (-4.67,-2.63,2.49,4.47):
        front(z,.35,.18,2.04,"station_edge",1)
    for z in (-4.02,-2.64,-.64,.25,1.78,3.2):
        front(z,2.79,.75,.58,"station_ink",1)
        front(z+.065,2.84,.62,.49,"station_glass",2)
        front(z+.36,2.85,.038,.47,"station_ink",3)
        front(z+.04,2.76,.70,.062,"station_edge",2)
    for z in (-2.32,1.22):
        front(z,.53,1.11,1.72,"station_glass",2)
        front(z,.52,.045,1.76,"station_ink",3)
        front(z+.01,1.23,1.10,.074,"station_wood",3)
    front(-1.14,.11,2.28,2.31,"station_wood",2)
    front(-.98,.25,1.96,1.93,"station_ink",3)
    for z in (-.88,.05):
        front(z,.34,.83,1.76,"station_glass",4)
        front(z,1.74,.83,.075,"station_lit",5)
        front(z,.31,.83,.12,"station_wood",5)
    # The centre reads as a small public building, not a blank dead end.
    m.box(17.44,2.49,-1.85,1.14,.13,3.7,"station_ink")
    m.box(17.50,2.63,-1.77,1.13,.115,3.54,"station_tile")
    m.box(17.40,2.40,-1.89,.09,.14,3.78,"station_wood")
    front(-.86,3.06,1.72,.45,"station_arch",3)
    front(-.64,3.25,1.28,.075,"station_edge",4)
    # A simple stepped vestibule is decorative and outside the playable route.
    m.box(18.04,.05,-1.35,.66,.08,2.7,"station_plinth")
    m.box(17.86,-.02,-1.42,.54,.076,2.84,"foot_ink")


def backdrop():
    PALETTE.update(COLORS)
    m = Mesh(1)
    station(m)
    # Garden end: leaf volumes clustered by height, rather than cube hedges.
    for i,(z,h) in enumerate(((-6.1,4.5),(-3.1,4.6),(-.35,5.1),(2.36,4.3),(5.22,5.0))):
        x=-21.1-.57*(i%2)
        m.box(x-.12,.15,z-.12,.24,h-.95,.24,"bark")
        oval(m,(x,h-1,z),(1.37,1.26,1.61),"canopy_ink",.07*i)
        oval(m,(x+.34,h-.61,z-.47),(1.37,1.19,1.2),"canopy_mid",.13*i)
        oval(m,(x+.1,h+.05,z+.36),(1.06,1.06,1.37),"canopy_light",.19*i)
    # Break the two low roof rows with stepped, lower-contrast silhouettes.
    for sign in (-1,1):
        band = Mesh(sign)
        for x,y,w,z,d,color in [
            (-15.7,7.0,4.8,18.6,4.1,"mist_gray"),(-10.3,8.35,4.2,20.5,3.6,"distant_cream"),
            (-5.6,6.9,4.4,17.7,4.3,"mist_rose"),(-.6,9.15,4.6,21.5,4.2,"mist_gray"),
            (4.5,7.55,4.6,19.4,3.5,"distant_cream"),(9.6,8.63,4.3,22.8,4.3,"mist_rose"),
            (14.4,7.4,4.4,18.2,4.8,"mist_gray")]:
            y -= .54 if sign < 0 else 0.
            band.box(x,.07,z,w,y,d,color)
            band.roof(x-.12,y+.02,z-.16,w+.24,d+.32,.58 if w>4.4 else .8,"mist_roof")
            for level in (y-1.31,y-2.48):
                band.box(x+.10,level-.14,z-.056,w-.20,.054,.070,"distant_nook")
                for j in range(3):
                    band.box(x+.5+j*(w-1.0)/3,level,z-.04,.7,.50,.055,"distant_nook")
        for color, tris in band.faces.items():
            m.faces[color].extend(tris)
    for x,z,w,d,h,color in [(25.3,-9.8,3.6,6.0,7.25,"mist_rose"),
                            (26.9,-3.45,4.7,5.0,6.2,"mist_gray"),
                            (23.1,2.8,4.4,6.6,8.05,"distant_cream"),
                            (28.4,8.7,3.8,5.1,8.4,"mist_gray"),
                            (-29.8,-7.6,4.7,5.0,6.4,"mist_rose"),
                            (-30.8,-2.14,4.4,6.1,7.45,"mist_gray"),
                            (-28.4,4.4,3.5,7.,6.65,"distant_cream")]:
        m.box(x,.09,z,w,h,d,color)
        m.roof(x-.14,h+.06,z-.16,w+.28,d+.32,.75,"mist_roof")
        front_x = x-.06 if x>0 else x+w-.01
        for i in range(4):
            m.box(front_x,h-1.38,z+.53+i*(d-1.06)/4,.069,.56,.59,"distant_nook")
    # The complete decorative mesh, not just its bounding box, stays outside
    # the camera/player test corridor. No extra collision or nav blockers.
    if any(abs(x)<14 and abs(z)<3.8 for tris in m.faces.values()
           for tri in tris for x,_,z in tri):
        raise ValueError("Backdrop geometry intrudes into the playable corridor")
    return m.glb("Illustrated Station and Garden Skyline")


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path)
    p.add_argument("out",type=Path)
    a=p.parse_args()
    source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source):
        p.error("new directory outside project required")
    project=json.loads((source/"fate.project.json").read_bytes())
    recipe_path=Path(project["recipe"])
    if recipe_path.name != str(recipe_path):
        p.error("expected the local street Recipe")
    recipe=json.loads((source/recipe_path).read_bytes())
    if (recipe["name"]!="Authored Street" or recipe["steps"] or not all(
            "painted-window" in json.loads((source/f"original-street-{side}/mesh.asset.json")
            .read_bytes())["semantic"]["tags"] for side in ("north","south"))):
        p.error("expected the previously verified painted street")
    if any(i["id"]==ASSET_ID for i in recipe["static_instances"]):
        p.error("street already has a depth layer")
    raw=backdrop()
    fingerprint=digest(raw)
    shutil.copytree(source,out)
    asset=out/ASSET_ID
    asset.mkdir()
    (asset/"mesh.glb").write_bytes(raw)
    write_json(asset/"mesh.asset.json",{
        "asset":{"id":"fate.scene."+ASSET_ID,"version":"0.1.0","name":"Illustrated Station and Garden Skyline","type":"SceneAsset"},
        "semantic":{"category":"environment","subtype":"static_mesh","tags":["original-street","skyline"]},
        "runtime":{"format":"glb","entry":"mesh.glb","sha256":fingerprint},
        "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
        "dependencies":[],
        "provenance":{"author":"Fate Engine project","source":"native/tools/author_street_depth.py"},
        "license":{"id":"CC0-1.0","commercial_use":True,"redistribution":True,
                   "derivatives":True,"attribution":"not_required"}})
    recipe["static_instances"].append({"id":ASSET_ID,"asset_manifest":f"{ASSET_ID}/mesh.asset.json",
        "runtime_sha256":fingerprint,"position_meters":[0,0,0],"collision_mode":"visual_only"})
    write_json(out/recipe_path,recipe)


if __name__=="__main__":
    main()
