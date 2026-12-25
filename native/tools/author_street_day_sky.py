#!/usr/bin/env python3
"""Author a continuous original illustrated daytime panorama in the Fate street."""
import argparse
from hashlib import sha256
from io import BytesIO
import json
import math
from pathlib import Path
import shutil

from PIL import Image, ImageDraw, ImageFilter

from author_street_depth import ASSET_ID as STREET_DEPTH_ID
from author_street_shop_rows import Mesh, write_json

ASSET_ID = "original-street-day-sky"
COORDS = (1024,512)
LATITUDE_RINGS = 20
LONGITUDE_SLICES = 80
RADIUS = 65
EYE_ORIGIN = 1.35


def paint():
    width,height=COORDS
    image=Image.new("RGB",COORDS)
    draw=ImageDraw.Draw(image)
    # SRGB stops represent an art-directed backdrop, not scene lighting.
    stops=[(0,(86,145,183)),(.24,(121,179,208)),(.41,(170,204,218)),
           (.486,(215,222,217)),(.528,(205,215,212)),(.63,(161,172,169)),
           (1,(132,147,146))]
    for y in range(height):
        v=(y+.5)/height
        (a,c),(b,d)=next(((a,c),(b,d)) for (a,c),(b,d) in zip(stops,stops[1:]) if v<b)
        t=(v-a)/(b-a)
        draw.line((0,y,width-1,y),fill=tuple(round(x+(z-x)*t) for x,z in zip(c,d,strict=True)))
    # Paint broad lobes, a little lower blue-grey volume and spaced wisps.
    # Marks wrap modulo one turn and remain in the upper hemisphere.
    cloud=[
        (0.,.81),(.10,.70),(.22,.66),(.27,.49),(.36,.39),(.41,.21),(.52,.17),
        (.57,.29),(.67,.24),(.75,.40),(.86,.45),(.91,.55),(1.,.72),
        (.95,.85),(.80,.88),(.64,.94),(.43,.88),(.22,.92),(.10,.88)]
    feather=[(0,.79),(.12,.68),(.35,.59),(.48,.45),(.61,.46),(.72,.37),
             (.88,.49),(1,.64),(.80,.68),(.72,.79),(.49,.75),(.34,.91),(.18,.82)]
    distant=[(0,.85),(.18,.73),(.20,.58),(.35,.49),(.38,.32),(.47,.29),
             (.54,.39),(.63,.28),(.76,.36),(.79,.58),(1,.73),(.90,.84),
             (.69,.89),(.36,.86),(.16,.94)]
    strips=[(12,194,133,27,distant),(190,153,192,32,feather),
            (366,200,111,26,distant),(537,171,155,44,cloud),
            (746,142,192,26,feather),(924,204,125,19,distant)]
    haze=Image.new("RGBA",COORDS)
    wash=ImageDraw.Draw(haze)

    def smooth(points):
        for i in range(len(points)):
            p,q,r,s=(points[(i+j)%len(points)] for j in (-1,0,1,2))
            for step in range(4):
                t=step/4
                yield tuple(.5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+
                               (-a+3*b-3*c+d)*t*t*t)
                            for a,b,c,d in zip(p,q,r,s,strict=True))

    for cx,cy,w,h,shape in strips:
        for offset in (-width,0,width):
            x=cx+offset
            wash.polygon([(x+w*u,cy+h*(.22+.78*v)) for u,v in smooth(shape)],
                         fill=(163,180,189,124))
            wash.polygon([(x+w*(.012+.976*u),cy+h*(.89*v)) for u,v in smooth(shape)],
                         fill=(246,239,223,192))
            top=[p for p in shape if p[1]<.80] + [(.86,.67),(.48,.59),(.24,.75)]
            wash.polygon([(x+w*(.072+.856*u),cy+h*(.025+.72*v)) for u,v in smooth(top)],
                         fill=(255,250,240,160))
    # Tile before blur so the 360-degree seam shares neighboring pixels.
    periodic=Image.new("RGBA",(width*3,height))
    for i in range(3):
        periodic.paste(haze,(i*width,0))
    blend=periodic.filter(ImageFilter.GaussianBlur(1.1)).crop((width,0,width*2,height))
    result=Image.alpha_composite(image.convert("RGBA"),blend).convert("RGB")
    stream=BytesIO()
    result.save(stream,format="PNG",compress_level=9)
    return stream.getvalue()


def sky():
    m=Mesh(1)
    uv=[]
    material="ivory"
    def sample(i,j):
        theta=2*math.pi*(i%LONGITUDE_SLICES)/LONGITUDE_SLICES
        p=math.pi/2-j*math.pi/LATITUDE_RINGS
        if j in (0,LATITUDE_RINGS):
            return (0,EYE_ORIGIN+(RADIUS if j==0 else -RADIUS),0)
        r=RADIUS*math.cos(p)
        return (r*math.cos(theta),EYE_ORIGIN+RADIUS*math.sin(p),r*math.sin(theta))

    for j in range(LATITUDE_RINGS):
        for i in range(LONGITUDE_SLICES):
            for indices in (((i,j),(i+1,j),(i+1,j+1)),((i,j),(i+1,j+1),(i,j+1))):
                points=tuple(sample(a,b) for a,b in indices)
                if len(set(points))!=3:
                    continue
                P,Q,R=points
                a=[q-p for p,q in zip(P,Q,strict=True)]
                b=[r-p for p,r in zip(P,R,strict=True)]
                n=[a[(k+1)%3]*b[(k+2)%3]-a[(k+2)%3]*b[(k+1)%3] for k in range(3)]
                # All triangle fronts face toward the street, including both poles.
                if sum(x*y for x,y in zip(n,(P[0],P[1]-EYE_ORIGIN,P[2]),strict=True))>0:
                    points=points[::-1]
                    indices=indices[::-1]
                m.faces[material].append(points)
                uv.extend(((i+.5 if b in (0,LATITUDE_RINGS) else a)/LONGITUDE_SLICES,
                           b/LATITUDE_RINGS) for a,b in indices)
    return m.glb("Painted Day Sky",illustrated=(material,paint(),uv))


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
            not any(i["id"]==STREET_DEPTH_ID and i["collision_mode"]=="visual_only"
                    for i in recipe["static_instances"]) or
            any(i["id"]==ASSET_ID for i in recipe["static_instances"])):
        p.error("requires the verified native depth street without a sky layer")
    raw=sky()
    fingerprint=sha256(raw).hexdigest()
    shutil.copytree(source,out)
    asset=out/ASSET_ID
    asset.mkdir()
    (asset/"mesh.glb").write_bytes(raw)
    write_json(asset/"mesh.asset.json",{
        "asset":{"id":"fate.scene."+ASSET_ID,"version":"0.1.0","name":"Painted Day Sky","type":"SceneAsset"},
        "semantic":{"category":"environment","subtype":"static_mesh","tags":["original-street","painted-sky"]},
        "runtime":{"format":"glb","entry":"mesh.glb","sha256":fingerprint},
        "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
        "dependencies":[],
        "provenance":{"author":"Fate Engine project","source":"native/tools/author_street_day_sky.py"},
        "license":{"id":"CC0-1.0","commercial_use":True,"redistribution":True,
                   "derivatives":True,"attribution":"not_required"}})
    recipe["static_instances"].append({"id":ASSET_ID,"asset_manifest":f"{ASSET_ID}/mesh.asset.json",
        "runtime_sha256":fingerprint,"position_meters":[0,0,0],"collision_mode":"visual_only","presentation_background":True})
    write_json(out/recipe_path,recipe)


if __name__=="__main__":
    main()
