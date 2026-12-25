#!/usr/bin/env python3
"""Author the original street's continuous cool asphalt and tiled footways.

All collision geometry/indices, placements, camera, motion and lighting data
stay intact. The same road texture is used for the center, both approaches and
junctions; the two sidewalks share the same painted atlas.
"""
import argparse
from copy import deepcopy
from io import BytesIO
import json
from pathlib import Path
import random
import shutil
import struct

from PIL import Image, ImageDraw, ImageFilter
from author_street_shop_rows import digest, original_asphalt, write_json

ROAD_IDS = ("original-street-road", "original-street-crossings")
ROW_IDS = ("original-street-north", "original-street-south")
W,H = 1024,512

def png(image):
    result=BytesIO()
    image.save(result,format="PNG",optimize=True)
    return result.getvalue()

def painted_asphalt(source_bytes):
    # Periodic blur: tile boundaries receive the same neighborhood as the
    # interior. Downsample first so the low-frequency brush areas survive
    # without gritty high-frequency contrast or hard repeat seams.
    source=Image.open(BytesIO(source_bytes)).convert("RGB").resize((1024,1024),Image.Resampling.LANCZOS)
    halo=12
    tiled=Image.new("RGB",(1024+2*halo,1024+2*halo))
    for dx in (-1024,0,1024):
        for dy in (-1024,0,1024):
            tiled.paste(source,(halo+dx,halo+dy))
    low=tiled.filter(ImageFilter.GaussianBlur(3.0)).crop((halo,halo,halo+1024,halo+1024)).convert("L")
    detail=source.convert("L")
    # The original CC0 road is near sRGB 58, warm and almost black at
    # scene-light levels. A cool slate midtone and reduced contrast let
    # dark cast shadows read clearly in a daylight anime environment.
    base=Image.blend(low,detail,.20)
    return png(Image.merge("RGB",tuple(base.point([max(0,min(255,round(mid+(x-58)*.82))) for x in range(256)])
                                     for mid in (96,103,111))))

def sidewalk_atlas():
    # 4.8 m repeat, same phase on both sides, top 384px and vertical face
    # 128px. Broad grout and quiet painted color variation remain stable
    # at walking-camera distance. All art original, no photographic noise.
    im=Image.new("RGB",(W,H),(171,177,173))
    d=ImageDraw.Draw(im)
    rnd=random.Random(20261222)
    def rect(x0,y0,x1,y1,c):
        d.rectangle((round(x0),round(y0),round(x1),round(y1)),fill=c)
    def shifted(base,k):
        return tuple(max(0,min(255,c+k)) for c in base)
    # Roadside cut-stone curb, outside edge and top highlight.
    rect(0,0,W-1,51,(166,174,173))
    rect(0,2,W-1,8,(211,214,201))
    rect(0,47,W-1,52,(138,149,149))
    for i in range(8):
        x=i*128
        rect(x,11,x+2,45,(137,149,150))
        rect(x+3,11,x+5,45,(184,193,187))
    # Staggered flagstones: grout wide enough to avoid aliased stipple.
    for y0,y1,offset in ((53,157,0),(158,271,64),(272,379,0)):
        rect(0,y0,W-1,y1,(146,155,155))
        for col in range(-1,9):
            x0=col*128+offset
            tint=rnd.randint(-5,6)
            c=shifted((188,190,179),tint)
            rect(x0+3,y0+3,x0+125,y1-3,c)
            rect(x0+5,y0+4,x0+124,y0+6,shifted(c,6))
            rect(x0+5,y1-6,x0+124,y1-4,shifted(c,-8))
            # A couple of broad, restrained hand-painted strokes.
            if 0<=x0<W-8:
                for k in range(2):
                    xx=x0+rnd.randint(12,75); yy=rnd.randint(y0+13,y1-14)
                    d.line((xx,yy,xx+rnd.randint(14,35),yy+1),fill=shifted(c,-4),width=2)
    # Repeat seams explicitly continuous (one centered joint at each cut).
    # Longitudinal tactile paving is intentionally on the inner half,
    # leaving the roadside flagstone and gutter distinguishable.
    rect(0,168,W-1,260,(145,135,111))
    for col in range(16):
        x=col*64
        c=shifted((195,166,101),2 if col%3 else -3)
        rect(x+2,171,x+61,257,c)
        for yy in (184,201,218,235):
            rect(x+7,yy,x+56,yy+6,(213,185,117))
            rect(x+7,yy+7,x+56,yy+9,(166,139,82))
    # Inset storm drain in the curb top, not an impassable raised prop.
    rect(415,13,510,45,(101,111,114))
    rect(419,16,506,42,(68,82,86))
    for x in range(425,506,11):
        rect(x,17,x+4,41,(138,151,150))
        rect(x,17,x+2,40,(166,175,168))
    rect(0,380,W-1,383,(159,169,166))
    # Vertical curb stone faces: broad stratified planes and joints.
    for y in range(384,H):
        t=(y-384)/127
        c=tuple(round(a*(1-t)+b*t) for a,b in zip((182,188,181),(143,154,153)))
        d.line((0,y,W-1,y),fill=c)
    for x in range(0,W,128):
        rect(x,385,x+2,511,(120,135,136))
        rect(x+3,385,x+4,511,(176,184,178))
    return png(im)

def decode(raw):
    if len(raw)<28 or raw[:4]!=b"glTF":
        raise ValueError("Expected GLB")
    _,version,total,n,kind=struct.unpack_from("<4sIII4s",raw)
    size,bin_kind=struct.unpack_from("<I4s",raw,20+n)
    if version!=2 or total!=len(raw) or kind!=b"JSON" or bin_kind!=b"BIN\0" or size!=len(raw)-28-n:
        raise ValueError("Unexpected GLB chunks")
    doc=json.loads(raw[20:20+n])
    if len(doc["buffers"])!=1 or doc["buffers"][0]["byteLength"]>size:
        raise ValueError("Expected embedded-only buffer")
    return doc,bytearray(raw[28+n:])

def encode(doc,buf):
    if len(buf)%4: raise ValueError("Unaligned GLB buffer")
    doc["buffers"][0]["byteLength"]=len(buf)
    raw=json.dumps(doc,separators=(",",":"),allow_nan=False).encode()
    raw+=b" "*(-len(raw)%4)
    return struct.pack("<4sII",b"glTF",2,28+len(raw)+len(buf))+struct.pack("<I4s",len(raw),b"JSON")+raw+struct.pack("<I4s",len(buf),b"BIN\0")+buf

def blob(doc,buf,view):
    v=doc["bufferViews"][view]
    return bytes(buf[v.get("byteOffset",0):v.get("byteOffset",0)+v["byteLength"]])

def append(doc,buf,raw,vertex=False):
    n=len(doc["bufferViews"])
    view={"buffer":0,"byteOffset":len(buf),"byteLength":len(raw)}
    if vertex: view["target"]=34962
    doc["bufferViews"].append(view)
    buf.extend(raw);buf.extend(b"\0"*(-len(buf)%4))
    return n

def road(raw,old_png,new_png):
    doc,buf=decode(raw)
    matches=[im for im in doc["images"] if blob(doc,buf,im["bufferView"])==old_png]
    if len(matches)!=1:
        raise ValueError("Expected one byte-identical original road texture")
    im,=matches
    im["bufferView"]=append(doc,buf,new_png)
    return encode(doc,buf)

def sidewalk(raw,atlas):
    doc,buf=decode(raw)
    parts=[p for p in doc["meshes"][0]["primitives"]
           if doc["materials"][p["material"]]["name"]=="concrete"]
    part,=parts
    if "TEXCOORD_0" in part["attributes"]:
        raise ValueError("Expected untouched sidewalk material")
    access=doc["accessors"][part["attributes"]["POSITION"]]
    if access["componentType"]!=5126 or access["type"]!="VEC3" or access["count"]!=36:
        raise ValueError("Unexpected walkway mesh")
    points=list(struct.iter_unpack("<fff",blob(doc,buf,access["bufferView"])))
    if len(points)!=36 or abs(min(abs(z) for _,_,z in points)-2.62)>1.e-5 or abs(max(abs(z) for _,_,z in points)-3.64)>1.e-5:
        raise ValueError("Changed sidewalk dimensions")
    uv=[]
    for i in range(0,len(points),3):
        face=points[i:i+3]
        top=all(abs(y-.11)<1.e-5 for _,y,_ in face)
        for x,y,z in face:
            # Use the true top primitive, not a floating decal or new collider.
            u=x/4.8
            v=(2+379*(abs(z)-2.62)/1.02)/H if top else (386+123*(.11-y)/.36)/H
            uv.extend((u,max(0,min(1,v))))
    view=append(doc,buf,struct.pack("<"+"f"*len(uv),*uv),True)
    part["attributes"]["TEXCOORD_0"]=len(doc["accessors"])
    doc["accessors"].append({"bufferView":view,"componentType":5126,"type":"VEC2","count":len(points)})
    material=doc["materials"][part["material"]]["pbrMetallicRoughness"]
    material["baseColorFactor"]=[1,1,1,1]
    material["baseColorTexture"]={"index":len(doc["textures"])}
    doc["textures"].append({"source":len(doc["images"]),"sampler":len(doc["samplers"])})
    doc["samplers"].append({"wrapS":10497,"wrapT":33071,"minFilter":9987,"magFilter":9729})
    doc["images"].append({"mimeType":"image/png","bufferView":append(doc,buf,atlas)})
    return encode(doc,buf)

def unchanged_geometry(before,after):
    a,ab=decode(before);b,bb=decode(after)
    # Original binary prefix includes every old mesh attribute/index/material
    # image. Old accessors, mesh primitive topology and node graph immutable.
    if bb[:len(ab)]!=ab or b["accessors"][:len(a["accessors"])]!=a["accessors"]:
        raise ValueError("Existing binary geometry or accessors changed")
    if a.get("nodes")!=b.get("nodes") or a.get("scenes")!=b.get("scenes"):
        raise ValueError("Scene transforms changed")
    for am,bm in zip(a["meshes"],b["meshes"],strict=True):
        for ap,bp in zip(am["primitives"],bm["primitives"],strict=True):
            normalized=deepcopy(bp)
            if "TEXCOORD_0" not in ap["attributes"]:
                normalized["attributes"].pop("TEXCOORD_0",None)
            if normalized!=ap:
                raise ValueError("Mesh topology changed")

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path)
    p.add_argument("out",type=Path)
    a=p.parse_args()
    source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source):p.error("Separate new project required")
    project=json.loads((source/"fate.project.json").read_bytes())
    recipe_path=Path(project["recipe"])
    if recipe_path.name!=str(recipe_path):p.error("Local Recipe required")
    recipe=json.loads((source/recipe_path).read_bytes())
    if recipe["name"]!="Authored Street" or recipe["steps"]:p.error("Expected authored street")
    instances={i["id"]:i for i in recipe["static_instances"]}
    original,_,_=original_asphalt(source,project)
    asphalt=painted_asphalt(original)
    atlas=sidewalk_atlas()
    revisions=[]
    for key,path in [("base",project["asset_manifest"]),*((key,instances[key]["asset_manifest"]) for key in ROAD_IDS+ROW_IDS)]:
        manifest=(source/path).resolve(strict=True)
        if not manifest.is_relative_to(source):p.error("External asset manifest")
        data=json.loads(manifest.read_bytes())
        file=(manifest.parent/data["runtime"]["entry"]).resolve(strict=True)
        if not file.is_relative_to(source) or data["license"]["id"]!="CC0-1.0":p.error("Invalid street asset")
        raw=file.read_bytes()
        if digest(raw)!=data["runtime"]["sha256"] or (key!="base" and digest(raw)!=instances[key]["runtime_sha256"]):
            p.error("Previous signed revision mismatch")
        changed=sidewalk(raw,atlas) if key in ROW_IDS else road(raw,original,asphalt)
        unchanged_geometry(raw,changed)
        data["runtime"]["sha256"]=digest(changed)
        data["semantic"]["tags"].append("painted-surface-finish")
        data["asset"]["version"]="0.4.0"
        data["provenance"]["source"]+="; native/tools/author_street_surface_finish.py"
        if key not in ROW_IDS:
            data["provenance"]["author"]="Quaternius (source asset/texture); Fate Engine (NPR color grade)"
        if key!="base":instances[key]["runtime_sha256"]=digest(changed)
        revisions.append((manifest.relative_to(source),file.relative_to(source),data,changed))
    shutil.copytree(source,out)
    for mf,f,data,raw in revisions:
        (out/f).write_bytes(raw);write_json(out/mf,data)
    write_json(out/recipe_path,recipe)
    print(json.dumps({"road_texture_sha256":digest(asphalt),"sidewalk_atlas_sha256":digest(atlas),
                      "same_geometry":True,"asset_revisions":len(revisions)},indent=2))

if __name__=="__main__":
    main()
