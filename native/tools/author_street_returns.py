#!/usr/bin/env python3
"""Finish the exposed west corner shop elevations with authored side elevations."""
import argparse
from io import BytesIO
import json
from pathlib import Path
import shutil
import struct
import random

from PIL import Image, ImageDraw
from author_garden_canopy import CANOPY
from author_street_shop_rows import Mesh, PALETTE, digest, write_json

ASSET_ID = "original-street-painted-returns"
# Exact outer planes from the existing north/south collidable store meshes.
# Coordinates are x, y bottom/top, signed z min/max, original wall material.
WALLS = (
    ("north", -11.0, .10, 4.50, 3.83, 7.38, "sage"),
    ("south", -11.35, .10, 4.65, -8.01, -4.46, "plaster"),
    ("north", -13.0, .11, 4.91, 10.30, 13.30, "cream"),
    ("south", -13.0, .11, 4.91, -13.30, -10.30, "cream"),
)
# 6 individual paintings, 504x632 content plus 4px edge-extension.
TW, TH, G = 512, 640, 4
IW, IH = TW-2*G, TH-2*G
COLS, ROWS = 3, 2
# Road-facing planes on the two rear corner blocks, also visible during
# a westward crossing. Keep these exact projections behind the fore row.
FRONTS = (
    ("north",10.30,.11,4.91,-13.0,-8.18,"cream"),
    ("south",-10.30,.11,4.91,-13.0,-8.18,"cream"),
)



def host_wall(root, wall, front=False):
    side, plane,y0,y1,a0,a1, material=wall
    raw=(root/f"original-street-{side}"/"mesh.glb").read_bytes()
    n=struct.unpack_from("<I",raw,12)[0]
    doc=json.loads(raw[20:20+n])
    blob=raw[28+n:]
    found=0
    for part in doc["meshes"][0]["primitives"]:
        if doc["materials"][part["material"]]["name"]!=material:
            continue
        acc=doc["accessors"][part["attributes"]["POSITION"]]
        view=doc["bufferViews"][acc["bufferView"]]
        pos=list(struct.iter_unpack("<fff",blob[view["byteOffset"]:view["byteOffset"]+view["byteLength"]]))
        for i in range(0,len(pos),3):
            xs,ys,zs=zip(*pos[i:i+3])
            const,span=(zs,xs) if front else (xs,zs)
            close=lambda a,b:abs(a-b)<1e-4
            if (all(close(v,plane) for v in const) and close(min(ys),y0) and close(max(ys),y1)
                and close(min(span),a0) and close(max(span),a1)):
                found+=1
    if found!=2:
        raise ValueError(f"Expected the original complete return plane, not moved geometry: {wall}")


def color(code, delta=(0,0,0)):
    a=bytes.fromhex(code.lstrip("#"))
    return tuple(max(0,min(255,c+d)) for c,d in zip(a,delta))


def elevation(i, wall):
    base=PALETTE[wall[-1]]
    quiet=i>=2
    im=Image.new("RGB",(IW,IH))
    d=ImageDraw.Draw(im)
    # Slight cool upper shadow + a lower, warmer plaster wash. No heavy
    # random photographic noise, which would flicker under camera movement.
    for y in range(IH):
        t=y/(IH-1)
        shade=round(-7+7*t)-max(0,12-y)//2
        d.line((0,y,IW,y),fill=color(base,(shade,shade,shade+2)))
    def rect(x,y,w,h,c):
        d.rectangle((round(x),round(y),round(x+w),round(y+h)),fill=c)
    def line(pts,c,w=1):
        d.line(pts,fill=c,width=w)
    def stained_edge(x):
        for k in range(3):
            line([(x+k*2,0),(x+k*2+1,IH*.28),(x+k*2,IH*.47)],color(base,(-10,-8,-5)),1)
    stained_edge(14)
    stained_edge(IW-18)
    # Eaves shadow, staggered plaster inset and base stone work.
    rect(0,0,IW,18,color(base,(-31,-30,-25)))
    rect(0,19,IW,5,color(base,(-12,-11,-7)))
    rect(0,IH-94,IW,94,"#a5a091" if i==0 else "#b0a598")
    rect(0,IH-99,IW,6,"#79776d")
    rect(0,IH-91,IW,3,"#c5beb0")
    for y in (IH-69,IH-36):
        line([(0,y),(IW,y)],"#969080",2)
        offset=28 if y==IH-69 else 93
        for x in range(offset,IW,132):
            line([(x,y),(x,min(IH,y+34))],"#999383",2)
    rnd=random.Random(49+i)
    for _ in range(18):
        x,y=rnd.randint(18,IW-53),rnd.randint(IH-145,IH-106)
        line([(x,y),(x+12+rnd.randrange(18),y+1)],color(base,(-9,-7,-6)),rnd.choice((1,2)))

    def window(x,y,w,h,shutters=False,screen=False):
        # Recess shadow underneath a wood surround, deep painted blue glass,
        # a soft oblique sky reflection, two muntins and a stone drip sill.
        frame="#66584a" if i!=1 else "#776454"
        rect(x-9,y+8,w+19,h+10,color(base,(-23,-20,-16)))
        rect(x-6,y-6,w+12,h+12,frame)
        rect(x,y,w,h,"#41545c")
        for v in range(3,h-2):
            t=v/h
            a,b=color("76949d"),color("425356")
            rect(x+3,y+v,w-6,1,tuple(round(a0*(1-t)+b0*t) for a0,b0 in zip(a,b)))
        d.polygon([(x+4,y+6),(x+w*.58,y+4),(x+4,y+h*.56)],fill="#9db4b5")
        d.polygon([(x+w*.48,y+h*.73),(x+w-4,y+h*.51),(x+w-4,y+h*.60),(x+w*.48,y+h*.80)],fill="#829ca3")
        rect(x+w*.48,y+2,4,h-4,frame)
        rect(x+2,y+h*.58,w-4,4,frame)
        rect(x-9,y+h+8,w+18,8,"#9b9180")
        rect(x-12,y+h+6,w+24,4,"#cfc2a9")
        if shutters:
            for a in (x-34,x+w+10):
                rect(a,y-3,24,h+7,"#647972")
                for yy in range(y+5,y+h,10):
                    line([(a+3,yy),(a+21,yy)],"#4f625f",2)
                line([(a+3,y+1),(a+3,y+h)],"#8c9a87",2)
        if screen:
            for a in range(x+10,x+w-3,14):
                line([(a,y+3),(a,y+h-3)],"#7e7668",2)

    if not quiet:
        if i==0:
            window(69,111,139,151,True)
            window(300,111,139,151,True)
            window(95,345,248,144,False,True)
            # Shallow panelled side entry/louver on the far end, not a
            # traversable door and deliberately not shaped like the hero entrance.
            rect(387,367,77,128,"#655c4f")
            rect(395,378,61,110,"#706a5a")
            for y in range(386,480,9):line([(398,y),(452,y)],"#554f46",3)
        else:
            window(65,106,151,152,False,True)
            window(290,106,151,152,False,True)
            window(76,345,150,142)
            window(284,345,150,142)
            rect(47,301,156,8,"#97816a")
            rect(42,293,166,5,"#b6a084")
        # Join the horizontal frontage beam around the corner.
        rect(0,287,IW,17,"#776b58" if i==0 else "#8c745f")
        rect(0,287,IW,3,"#af9a7d")
    elif i<4:
        for x in (60,283):
            window(x,115,155,140,False,True)
            window(x,334,155,139,False,True)
        rect(0,292,IW,9,color(base,(-21,-17,-12)))
    else:
        for x in (47,207,365):
            window(x,115,96,132,False,i==4)
        rect(0,284,IW,12,color(base,(-25,-21,-16)))
        # A secondary service frontage, shut to make the scene boundary
        # legible while keeping the actual collision untouched.
        rect(41,329,260,202,"#7c7c70")
        rect(52,340,238,187,"#96998c")
        for yy in range(346,524,11):
            line([(54,yy),(287,yy)],"#788078",2)
        rect(44,521,255,6,"#555959")
        window(344,349,105,120,False,True)
    # rainwater run and expansion joint with small fittings, no protruding poles
    px=IW-25 if i%2==0 else 18
    rect(px+3,18,8,IH-115,color(base,(-20,-20,-14)))
    rect(px,18,7,IH-113,"#737f78")
    rect(px+1,18,2,IH-113,"#9d9d8a")
    for y in (126,307,499):
        rect(px-3,y,13,4,"#646b66")
    return im


def make_asset(root):
    m=Mesh(1)
    palette="painted_return"
    PALETTE[palette]="ffffff"
    atlas=Image.new("RGB",(COLS*TW,ROWS*TH))
    uv=[]
    for i,wall in enumerate(WALLS+FRONTS):
        front=i>=len(WALLS)
        host_wall(root,wall,front)
        side,plane,y0,y1,a0,a1,_=wall
        im=elevation(i,wall)
        col,row=i%COLS*TW,i//COLS*TH
        atlas.paste(im,(col+G,row+G))
        for a,b in ((0,col),(IW-1,col+TW-G)):
            atlas.paste(im.crop((a,0,a+1,IH)).resize((G,IH)),(b,row+G))
        for a,b in ((row+G,row),(row+TH-G-1,row+TH-G)):
            atlas.paste(atlas.crop((col,a,col+TW,a+1)).resize((TW,G)),(col,b))
        # 12 mm outward paint plane, guard original host geometry.
        y0+=.002;y1-=.002;a0+=.002;a1-=.002
        if front:
            p=plane-(.012 if side=="north" else -.012)
            pts=[(a0,y0,p),(a0,y1,p),(a1,y1,p),(a1,y0,p)]
        else:
            p=plane-.012
            pts=[(p,y0,a0),(p,y0,a1),(p,y1,a1),(p,y1,a0)]
        winding=((0,1,2),(0,2,3))
        if front and side=="south":
            winding=tuple(tuple(reversed(t)) for t in winding)
        for triangle in winding:
            coords=tuple(pts[j] for j in triangle)
            m.faces[palette].append(coords)
            for x,y,z in coords:
                u=((x if front else z)-a0)/(a1-a0)
                v=(y1-y)/(y1-y0)
                uv.append(((col+G+.5+(IW-1)*u)/(COLS*TW),(row+G+.5+(IH-1)*v)/(ROWS*TH)))
    buff=BytesIO()
    atlas.save(buff,format="PNG",compress_level=9)
    return m.glb("Painted West Side Elevations",illustrated=(palette,buff.getvalue(),uv))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path)
    p.add_argument("out",type=Path)
    a=p.parse_args()
    source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source):
        p.error("choose a new project directory")
    project=json.loads((source/"fate.project.json").read_bytes())
    route=Path(project["recipe"])
    if route.name!=str(route):
        p.error("expected local Recipe")
    recipe=json.loads((source/route).read_bytes())
    instances=recipe["static_instances"]
    by_id={i["id"]:i for i in instances}
    if (recipe["name"]!="Authored Street" or recipe["steps"] or
        by_id.get(CANOPY,{}).get("collision_mode")!="visual_only" or ASSET_ID in by_id):
        p.error("expected the verified canopy project")
    for side in ("north","south"):
        asset_id=f"original-street-{side}"
        target=by_id.get(asset_id,{})
        path=source/asset_id
        manifest=json.loads((path/"mesh.asset.json").read_bytes())
        if (target.get("asset_manifest")!=f"{asset_id}/mesh.asset.json" or
            target.get("runtime_sha256")!=manifest["runtime"]["sha256"] or
            digest((path/"mesh.glb").read_bytes())!=target["runtime_sha256"] or
            target.get("position_meters")!=[0,0,0] or
            target.get("uniform_scale",1)!=1 or target.get("yaw_degrees",0)!=0 or
            target.get("collision_mode")!="mesh"):
            p.error("original signed storefront location or digest changed")
    raw=make_asset(source)
    fingerprint=digest(raw)
    shutil.copytree(source,out)
    asset=out/ASSET_ID
    asset.mkdir()
    (asset/"mesh.glb").write_bytes(raw)
    write_json(asset/"mesh.asset.json",{
        "asset":{"id":"fate.scene."+ASSET_ID,"version":"0.1.0","name":"Painted Shop Returns","type":"SceneAsset"},
        "semantic":{"category":"environment","subtype":"static_mesh","tags":["original-street","painted-returns"]},
        "runtime":{"format":"glb","entry":"mesh.glb","sha256":fingerprint},
        "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
        "dependencies":[],
        "provenance":{"author":"Fate Engine project","source":"native/tools/author_street_returns.py"},
        "license":{"id":"CC0-1.0","commercial_use":True,"redistribution":True,
                   "derivatives":True,"attribution":"not_required"}})
    instances.append({"id":ASSET_ID,"asset_manifest":f"{ASSET_ID}/mesh.asset.json","runtime_sha256":fingerprint,
                      "position_meters":[0,0,0],"collision_mode":"visual_only"})
    write_json(out/route,recipe)


if __name__=="__main__":
    main()
