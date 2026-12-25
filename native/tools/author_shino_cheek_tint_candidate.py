#!/usr/bin/env python3
"""Create a reversible cheek color accent on Shino's pinned face texture.

UV centers were measured on the actual face mesh below both eyes (not
placed in screen coordinates). Preserve all original geometry/bone/morph
data, alpha and texture pixels outside the two cheek UV regions.
"""
import argparse, hashlib, io, json, struct
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

PIN="cfbf65aca263f762b5e23a3924bc55f73263af4f62f58b8877b3b71c12b5bc9e"
IMAGE="F00_000_Face_00"

def sha(b):return hashlib.sha256(b).hexdigest()

def write(p,value):
    with p.open("x") as f:f.write(json.dumps(value,indent=2,ensure_ascii=False)+"\n")

def paint(image,style):
    src=np.array(image.convert("RGBA"));assert image.size==(1024,1024)
    yy,xx=np.mgrid[:1024,:1024]
    mask=np.zeros((1024,1024),dtype=float); allowed=np.zeros((1024,1024),dtype=bool)
    # Actual UV from x≈ +/-0.05 m, y≈1.452 m, z≈-.075 m.
    # Use softly rounded anime color patches rather than skin gloss.
    for cx in (346,678):
        dist=np.hypot((xx-cx)/78,(yy-636)/42)
        weight=np.clip(1-dist,0,1);weight=weight*weight*(3-2*weight)
        mask=np.maximum(mask,weight*(.31 if style=="soft" else .42))
        allowed|=(dist<1)
    color=np.array([245,147,153],dtype=float)
    result=src.copy()
    result[:,:,:3]=np.clip(np.rint(src[:,:,:3]*(1-mask[:,:,None])+color*mask[:,:,None]),0,255).astype(np.uint8)
    # Optional faint, short pen accents in the colored patch, not a beauty filter.
    if style=="ink":
        s=4;stroke=Image.new("L",(1024*s,1024*s),0);d=ImageDraw.Draw(stroke)
        for cx in (346,678):
            for i in (-1,0,1):
                x=cx+i*13
                d.line(((x-3)*s,633*s,(x+1)*s,644*s),fill=255,width=2*s)
        k=np.asarray(stroke.resize((1024,1024),Image.Resampling.LANCZOS),dtype=float)/255*.26
        ink=np.array([166,86,94])
        result[:,:,:3]=np.clip(np.rint(result[:,:,:3]*(1-k[:,:,None])+ink*k[:,:,None]),0,255).astype(np.uint8)
    assert np.array_equal(result[~allowed],src[~allowed]) and np.array_equal(result[:,:,3],src[:,:,3])
    return Image.fromarray(result,"RGBA"),int(np.sum(np.any(result!=src,axis=2)))

def author(project,style):
    project=project.resolve(strict=True);root=project.parent
    cfg=json.loads(project.read_text());mf=root/cfg["character"]["asset_manifest"];m=json.loads(mf.read_text());src=mf.parent/m["runtime"]["entry"];blob=src.read_bytes()
    if sha(blob)!=PIN or m["runtime"]["sha256"]!=PIN or m["license"]["id"]!="CC0-1.0":raise ValueError("Wrong pinned Shino asset")
    magic,version,length,jlen,kind=struct.unpack_from("<4sIII4s",blob)
    if (magic,version,length,kind)!=(b"glTF",2,len(blob),b"JSON"):raise ValueError("Invalid original GLB")
    blen,bkind=struct.unpack_from("<I4s",blob,20+jlen)
    if bkind!=b"BIN\0" or len(blob)!=28+jlen+blen:raise ValueError("Invalid original BIN")
    doc=json.loads(blob[20:20+jlen]);raw0=blob[28+jlen:];raw=bytearray(raw0)
    if len(doc["buffers"])!=1:raise ValueError("External data unsupported")
    im,=(x for x in doc["images"] if x.get("name")==IMAGE);view=doc["bufferViews"][im["bufferView"]];off=view.get("byteOffset",0);old=raw0[off:off+view["byteLength"]]
    img,count=paint(Image.open(io.BytesIO(old)),style);buf=io.BytesIO();img.save(buf,format="PNG",compress_level=6);new=buf.getvalue()
    raw.extend(b"\0"*(-len(raw)%4));idx=len(doc["bufferViews"]);doc["bufferViews"].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(new)));raw.extend(new);im.update(bufferView=idx,mimeType="image/png")
    assert raw[:len(raw0)]==raw0
    doc["buffers"][0]["byteLength"]=len(raw);raw.extend(b"\0"*(-len(raw)%4));js=json.dumps(doc,separators=(",",":"),ensure_ascii=False).encode();js+=b" "*(-len(js)%4)
    result=struct.pack("<4sIII4s",b"glTF",2,28+len(js)+len(raw),len(js),b"JSON")+js+struct.pack("<I4s",len(raw),b"BIN\0")+raw
    asset=mf.parent/f"shino-cheek-tint-{style}.vrm";outmf=mf.parent/f"cheek-tint-{style}.asset.json";proj=root/f"art-cheek-tint-{style}.project.json";receipt=root/f"art-cheek-tint-{style}.receipt.json"
    if any(x.exists() for x in (asset,outmf,proj,receipt)):raise FileExistsError("Keep previous review candidates")
    with asset.open("xb") as f:f.write(result)
    m["runtime"].update(entry=asset.name,sha256=sha(result));m["provenance"]["author"]+="; Fate Engine (cheek tint art)";m["provenance"]["source"]+="; native/tools/author_shino_cheek_tint_candidate.py"
    write(outmf,m);cfg["character"]["asset_manifest"]=outmf.relative_to(root).as_posix();write(proj,cfg)
    write(receipt,dict(source_sha256=PIN,candidate_sha256=sha(result),old_texture_sha256=sha(old),new_texture_sha256=sha(new),changed_cheek_texels=count,other_pixels_and_alpha_exact=True,original_buffer_bytes_preserved=len(raw0),artistic_acceptance=False))
    print(receipt.read_text())

if __name__=="__main__":
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("project",type=Path);a.add_argument("--style",choices=("soft","ink"),required=True);p=a.parse_args();author(p.project,p.style)
