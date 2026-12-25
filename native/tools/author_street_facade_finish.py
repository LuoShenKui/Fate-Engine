#!/usr/bin/env python3
"""Attach painted material maps and authored shop-identification art to the native street.

Only the two existing signed shop assets receive material UVs; vertices, index
buffers, transforms, and physical instances are preserved. Signs/trim are a
separate visual-only mesh attached to the original host elevations.
"""
import argparse
from copy import deepcopy
from io import BytesIO
import json
from pathlib import Path
import shutil
import struct

from PIL import Image,ImageDraw,ImageFont,ImageStat
from author_street_shop_rows import Mesh,PALETTE,digest,write_json
from author_street_surface_finish import decode,encode,blob,append,png,unchanged_geometry

SOURCE_SHA="0f7a8ce73800dd10afbf35c5714bcd56a51ef8fa92c1ce734572d5eb3219f53c"
FONT_SHA="b76b0433203017ca80401b2ee0dd69350349871c4b19d504c34dbdd80541690a"
SIGNS="original-street-shop-identity"
SIDES=("north","south")
BUILDINGS=((-11,4.0,4.5,"sage"),(-6.8,4.8,5.35,"plaster"),(-1.8,3.8,4.05,"store"),
           (2.2,5.5,5.05,"cream"),(7.9,4.0,4.65,"plaster"))
# Crop, target median RGB, intensity of generated brush variation, U/V repeat metres.
MATERIALS={
    "cream":(0,(227,218,200),.85,2.7,2.7),
    "plaster":(1,(213,192,165),.85,2.7,2.7),
    "sage":(2,(135,157,160),.86,2.5,1.8),
    "store":(3,(180,143,111),.75,1.6,2.4),
    "wood":(3,(110,86,68),.72,1.6,2.4),
}
# Sign copy belongs to fictional shops only. Each text line uses exact
# raster glyphs from the checked Noto Sans CJK JP font, not generated glyphs.
SHOP_NAMES=(
    ("花屋","こもれび", "FLOWER", "#f5e8c5","#557b70"),
    ("茶房","みずき", "TEA", "#e2d4a2","#4c596c"),
    ("修理工房","あさひ", "REPAIR", "#f4dfb8","#a05d44"),
    ("喫茶","ひだまり", "COFFEE", "#e8dfc4","#685142"),
    ("文具店","つばめ", "STATIONERY", "#e7e0ca","#657a86"),
)
SOUTH_NAMES=(
    ("花屋","しおり","FLOWER","#f7e5c7","#826583"),
    ("茶房","風の音","TEA","#e3dec0","#4b6663"),
    SHOP_NAMES[2],
    ("喫茶","青い鳥","COFFEE","#e8e1c4","#596974"),
    ("雑貨店","小路","VARIETY","#f0dfbc","#8c694e"),
)
TW,TH=512,160
G=4

def texture_tiles(path):
    data=path.read_bytes()
    if digest(data)!=SOURCE_SHA: raise ValueError("Generated texture source digest mismatch")
    with Image.open(BytesIO(data)) as im:
        if im.size!=(1254,1254) or im.mode!="RGB": raise ValueError("Unexpected generated atlas format")
        # Avoid cross-quadrant bleed; native mirror repeat gives continuous
        # color at the boundaries without stretching material across a wall.
        half=im.width//2
        tiles=[im.crop((x*half+4,y*half+4,(x+1)*half-4,(y+1)*half-4)).resize((512,512),Image.Resampling.LANCZOS)
               for y in range(2) for x in range(2)]
    result={}
    for name,(tile,*args) in MATERIALS.items():
        target,contrast,_,_=args
        old=tiles[tile]
        med=ImageStat.Stat(old).median
        result[name]=png(Image.merge("RGB",tuple(c.point([max(0,min(255,round(center+(n-origin)*contrast))) for n in range(256)])
                            for c,center,origin in zip(old.split(),target,med))))
    return result

def material_finish(raw,tiles):
    doc,buf=decode(raw)
    for part in doc["meshes"][0]["primitives"]:
        material=doc["materials"][part["material"]]
        name=material["name"]
        if name not in tiles:continue
        attrs=part["attributes"]
        if "TEXCOORD_0" in attrs:raise ValueError("Expected untouched original wall material")
        access=doc["accessors"][attrs["POSITION"]]
        if access["componentType"]!=5126 or access["type"]!="VEC3" or "indices" in part:
            raise ValueError("Expected original unindexed triangle geometry")
        pts=list(struct.iter_unpack("<fff",blob(doc,buf,access["bufferView"])))
        if len(pts)!=access["count"] or len(pts)%3:raise ValueError("Unexpected positions")
        su,sv=MATERIALS[name][-2:]
        uv=[]
        for i in range(0,len(pts),3):
            face=pts[i:i+3]
            spans=[max(v[j] for v in face)-min(v[j] for v in face) for j in range(3)]
            normal_axis=min(range(3),key=lambda j:spans[j])
            for x,y,z in face:
                # World-metre UV: horizontal/vertical axes follow each
                # planar elevation, including the two return sides.
                u,v=((z,-y) if normal_axis==0 else (x,z) if normal_axis==1 else (x,-y))
                uv.extend((u/su,v/sv))
        view=append(doc,buf,struct.pack("<"+"f"*len(uv),*uv),True)
        attrs["TEXCOORD_0"]=len(doc["accessors"])
        doc["accessors"].append({"bufferView":view,"componentType":5126,"type":"VEC2","count":len(pts)})
        pbr=material["pbrMetallicRoughness"]
        pbr["baseColorFactor"]=[1,1,1,1]
        pbr["baseColorTexture"]={"index":len(doc["textures"])}
        doc["textures"].append({"source":len(doc["images"]),"sampler":len(doc["samplers"])})
        doc["samplers"].append({"wrapS":33648,"wrapT":33648,"magFilter":9729,"minFilter":9987})
        doc["images"].append({"name":"Fate_NPR_"+name,"mimeType":"image/png","bufferView":append(doc,buf,tiles[name])})
    return encode(doc,buf)

def text_fit(draw,font_path,text,box,fill,max_size):
    x0,y0,x1,y1=box
    for size in range(max_size,12,-1):
        font=ImageFont.truetype(str(font_path),size,index=0)
        b=draw.textbbox((0,0),text,font=font)
        if b[2]-b[0]<x1-x0 and b[3]-b[1]<y1-y0:
            draw.text(((x0+x1-b[2]-b[0])/2,(y0+y1-b[3]-b[1])/2),text,font=font,fill=fill)
            return
    raise ValueError("Sign text does not fit")

def sign_image(name,font):
    category,shop,english,ink,panel=name
    w,h=TW-2*G,TH-2*G
    im=Image.new("RGB",(w,h),panel)
    d=ImageDraw.Draw(im)
    # Different shop families have different visual identities. Avoid a
    # row of identical franchise-like layouts.
    if english=="FLOWER":
        d.rectangle((4,4,w-5,h-5),outline=ink,width=3)
        # Original leaf/flower emblem and a small type label.
        for cx,cy in ((56,42),(43,59),(69,59),(56,75)):
            d.ellipse((cx-12,cy-10,cx+12,cy+10),fill=ink)
        d.ellipse((49,52,63,66),fill=panel)
        text_fit(d,font,category,(15,88,96,143),ink,32)
        text_fit(d,font,shop,(105,10,w-13,106),ink,66)
        text_fit(d,font,english,(108,108,w-12,h-8),ink,25)
    elif english=="TEA":
        d.rectangle((6,6,w-7,h-7),outline=ink,width=2)
        d.ellipse((20,30,104,114),outline=ink,width=3)
        text_fit(d,font,category,(22,32,102,110),ink,32)
        text_fit(d,font,shop,(122,13,w-15,139),ink,76)
    elif english=="REPAIR":
        d.rectangle((6,6,w-7,h-7),fill=ink)
        d.rectangle((12,12,w-13,h-13),outline=panel,width=3)
        text_fit(d,font,category,(20,13,w-20,61),panel,39)
        text_fit(d,font,shop,(20,64,w-20,h-15),panel,59)
    elif english=="COFFEE":
        d.rounded_rectangle((7,7,w-8,h-8),radius=13,outline=ink,width=3)
        # Little hand-drawn cup and saucer on the wooden fascia.
        d.rounded_rectangle((26,43,91,92),radius=12,fill=ink)
        d.arc((80,43,111,78),-90,90,fill=ink,width=6)
        d.line((20,99,105,99),fill=ink,width=4)
        d.line((47,34,54,20),fill=ink,width=3)
        text_fit(d,font,category,(122,6,230,37),ink,25)
        text_fit(d,font,shop,(120,36,w-14,112),ink,62)
        text_fit(d,font,english,(120,112,w-12,h-9),ink,26)
    else:
        d.rectangle((5,5,w-6,h-6),fill=ink)
        d.rectangle((9,9,w-10,44),fill=panel)
        text_fit(d,font,category+"   "+english,(15,10,w-15,43),ink,25)
        text_fit(d,font,shop,(15,48,w-15,h-12),panel,74)
    return im

def host_front(raw,x,w,z,top,name):
    doc,buf=decode(raw)
    found=0
    for part in doc["meshes"][0]["primitives"]:
        if doc["materials"][part["material"]]["name"]!=name:continue
        a=doc["accessors"][part["attributes"]["POSITION"]]
        pts=list(struct.iter_unpack("<fff",blob(doc,buf,a["bufferView"])))
        for i in range(0,len(pts),3):
            xx,yy,zz=zip(*pts[i:i+3])
            c=lambda a,b:abs(a-b)<1.e-5
            if (all(c(v,z) for v in zz) and c(min(xx),x) and c(max(xx),x+w)
                and c(min(yy),.10) and c(max(yy),top)):found+=1
    if found!=2:raise ValueError("Original host front plane does not match signed building")

def sign_asset(root,font):
    if digest(font.read_bytes())!=FONT_SHA:raise ValueError("Font fingerprint mismatch")
    names=[]
    m=Mesh(1)
    palette="identity_panel"
    PALETTE.update({palette:"ffffff","identity_frame":"625a50","identity_bracket":"777c74",
                    "identity_trim":"c5b99e","identity_dark":"595c59"})
    pending=[]
    for side in SIDES:
        sign=1 if side=="north" else -1
        raw=(root/f"original-street-{side}/mesh.glb").read_bytes()
        for k,(x,w,top,wall) in enumerate(BUILDINGS):
            if side=="south":
                x=-x-w+.55
                if k==2:continue
            z=3.83+.29*(k%3)+(.34 if sign<0 else 0)
            host_front(raw,x,w,z*sign,top,wall)
            names.append((SHOP_NAMES if sign>0 else SOUTH_NAMES)[k])
            # Attach relief fins, downpipes and upper eaves just outside the
            # existing host face. They do not occupy the walkable footway.
            g=Mesh(sign)
            for a in (x+.05,x+w-.15):
                g.box(a,.18,z-.075,.10,top-.39,.10,"identity_trim")
            g.box(x+.035,top-.37,z-.145,w-.07,.09,.17,"identity_frame")
            for a in (x+.105,x+w-.17):
                g.box(a,.22,z-.13,.055,top-.65,.075,"identity_bracket")
                for yy in (.67,1.83,3.1):
                    g.box(a-.016,yy,z-.14,.086,.07,.07,"identity_dark")
            # Wide fascia replaces the tiny pictogram visually, supported by
            # a slim frame ahead of its badge. Top/side relief remains 3D.
            span=min(w-.55,(1.95,2.05,2.28,2.55,2.15)[k])
            x0=x+(w-span)/2; x1=x0+span
            y0,y1=2.89,3.60
            zf=z-.29
            g.box(x0-.055,y0-.045,zf,span+.11,y1-y0+.09,.08,"identity_frame")
            for a in (x0+.08,x1-.14):
                g.box(a,y0-.09,z-.17,.06,.12,.14,"identity_bracket")
            for mat,tris in g.faces.items():m.faces[mat].extend(tris)
            # Real panel plane 4 mm ahead of frame. Opposite sides have
            # opposite orientation, so sign text is readable from street.
            points=((x0,y0,(zf-.004)*sign),(x0,y1,(zf-.004)*sign),
                    (x1,y1,(zf-.004)*sign),(x1,y0,(zf-.004)*sign))
            tris=((0,1,2),(0,2,3)) if sign>0 else ((2,1,0),(3,2,0))
            for tri in tris:
                m.faces[palette].append(tuple(points[j] for j in tri))
            pending.append((sign,tris))
    cols=3;rr=(len(names)+cols-1)//cols
    atlas=Image.new("RGB",(cols*TW,rr*TH),"#625a50")
    uv=[]
    for i,(name,(sign,tris)) in enumerate(zip(names,pending,strict=True)):
        art=sign_image(name,font)
        col,row=i%cols*TW,i//cols*TH
        atlas.paste(art,(col+G,row+G))
        iw,ih=art.size
        for a,b in ((0,col),(iw-1,col+TW-G)):
            atlas.paste(art.crop((a,0,a+1,ih)).resize((G,ih)),(b,row+G))
        for a,b in ((row+G,row),(row+TH-G-1,row+TH-G)):
            atlas.paste(atlas.crop((col,a,col+TW,a+1)).resize((TW,G)),(col,b))
        for tri in tris:
            for j in tri:
                # Real window negative control exposed mirrored north text.
                # In the engine, looking toward +Z shows +X at screen right.
                u=(j in (2,3)) if sign>0 else (j in (0,1))
                v=j in (0,3)
                uv.append(((col+G+.5+(iw-1)*u)/atlas.width,(row+G+.5+(ih-1)*v)/atlas.height))
    return m.glb("Shop Signs and Facade Relief",illustrated=(palette,png(atlas),uv)),len(names)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for arg in ("source","out","generated_atlas","font"):p.add_argument(arg,type=Path)
    a=p.parse_args()
    source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source):p.error("New external project required")
    project=json.loads((source/"fate.project.json").read_bytes())
    rp=Path(project["recipe"])
    if rp.name!=str(rp):p.error("Local Recipe required")
    recipe=json.loads((source/rp).read_bytes())
    instances={v["id"]:v for v in recipe["static_instances"]}
    if recipe["name"]!="Authored Street" or recipe["steps"] or SIGNS in instances:p.error("Expected authored street")
    tiles=texture_tiles(a.generated_atlas)
    revisions=[]
    for side in SIDES:
        key=f"original-street-{side}"
        manifest=(source/instances[key]["asset_manifest"]).resolve(strict=True)
        data=json.loads(manifest.read_bytes())
        file=manifest.parent/data["runtime"]["entry"]
        raw=file.read_bytes()
        if digest(raw)!=instances[key]["runtime_sha256"] or digest(raw)!=data["runtime"]["sha256"]:p.error("Previous texture revision mismatch")
        changed=material_finish(raw,tiles)
        unchanged_geometry(raw,changed)
        data["runtime"]["sha256"]=digest(changed)
        data["asset"]["version"]="0.5.0"
        data["semantic"]["tags"].append("painted-facade-materials")
        data["provenance"]["source"]+="; native/tools/author_street_facade_finish.py; generated albedo atlas SHA256 "+SOURCE_SHA
        data["provenance"]["author"]="Fate Engine project (geometry and material mapping); OpenAI image generation (source albedo)"
        # Project-local generated derivative: retain source attribution, no
        # new public CC0 dedication of the user's generated artwork.
        data["license"]={"id":"LicenseRef-Fate-Project-Art","commercial_use":True,"redistribution":True,
                         "derivatives":True,"attribution":"required"}
        instances[key]["runtime_sha256"]=digest(changed)
        revisions.append((manifest.relative_to(source),file.relative_to(source),data,changed))
    signs,count=sign_asset(source,a.font)
    checksum=digest(signs)
    shutil.copytree(source,out)
    for mf,f,data,raw in revisions:
        write_json(out/mf,data);(out/f).write_bytes(raw)
    asset=out/SIGNS;asset.mkdir();(asset/"mesh.glb").write_bytes(signs)
    write_json(asset/"mesh.asset.json",{
        "asset":{"id":"fate.scene."+SIGNS,"version":"0.1.0","name":"Shop Signs and Facade Relief","type":"SceneAsset"},
        "semantic":{"category":"environment","subtype":"static_mesh","tags":["original-street","shop-identity"]},
        "runtime":{"format":"glb","entry":"mesh.glb","sha256":checksum},
        "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
        "dependencies":[],"provenance":{"author":"Fate Engine project","source":"native/tools/author_street_facade_finish.py; text rasterized with Noto Sans CJK JP (SIL OFL)"},
        "license":{"id":"LicenseRef-Fate-Project-Art","commercial_use":True,"redistribution":True,"derivatives":True,"attribution":"not_required"}})
    recipe["static_instances"].append({"id":SIGNS,"asset_manifest":f"{SIGNS}/mesh.asset.json",
                                      "runtime_sha256":checksum,"position_meters":[0,0,0],"collision_mode":"visual_only"})
    write_json(out/rp,recipe)
    print(json.dumps({"material_sha256":{k:digest(v) for k,v in tiles.items()},
                      "shop_panels":count,"sign_asset_sha256":checksum,"geometry_unchanged":True},indent=2))

if __name__=="__main__":main()
