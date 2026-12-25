#!/usr/bin/env python3
"""Reversible hand-directed ear contour on the pinned CC0 Shino face atlas.

The two upper ear UV islands are traced using the original texture's visible
helix and concha shapes. Draw soft, warm, antialiased lines, not extra geometry
or an unrelated decal. Preserve the rest of the face atlas, alpha, original
buffer bytes, UVs, morphs, bones and scene exactly.
"""
import argparse, hashlib, io, json, struct
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

PIN="bd3fce127eb7f5833531f332e4d530e8c9e2fd19292aee7e8a420656f727690d"
IMAGE="F00_000_Face_00"
HELIX=[(44,83),(49,62),(64,47),(83,44),(106,41),(122,38),(140,32),(162,23),(183,25)]
CONCHA=[(114,51),(119,61),(118,77),(109,92),(99,102),(84,108),(70,105)]

def sha(b):return hashlib.sha256(b).hexdigest()

def write(p,d):
    with p.open("x") as f:f.write(json.dumps(d,ensure_ascii=False,indent=2)+"\n")

def smooth_polyline(points):
    v=np.array([points[0],*points,points[-1]],dtype=float);out=[]
    for i in range(len(points)-1):
        a,b,c,d=v[i:i+4]
        for t in np.linspace(0,1,18,endpoint=False):
            p=.5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t*t*t)
            out.append(p)
    out.append(np.array(points[-1],dtype=float))
    return out

def draw_ears(image,strength):
    src=np.array(image.convert("RGBA"));assert image.size==(1024,1024)
    scale=4; mask=Image.new("L",(1024*scale,1024*scale),0);draw=ImageDraw.Draw(mask)
    width,alpha=(4.2,.58) if strength=="soft" else (6.4,.78)
    for mirror in (False,True):
        for path,w in ((HELIX,width),(CONCHA,width*.82)):
            pts=smooth_polyline(path)
            for i,(a,b) in enumerate(zip(pts,pts[1:])):
                t=i/max(1,len(pts)-2); taper=(.40+.60*np.sin(np.pi*t)**.65)
                p=lambda pt:((1023-pt[0] if mirror else pt[0])*scale,pt[1]*scale)
                draw.line((p(a),p(b)),fill=255,width=max(1,round(w*taper*scale)))
    a=np.asarray(mask.resize((1024,1024),Image.Resampling.LANCZOS),dtype=float)/255*alpha
    allowed=np.zeros((1024,1024),bool);allowed[:180,:245]=True;allowed[:180,-245:]=True
    if np.any(a[~allowed]>0):raise ValueError("Stroke outside pinned ear UV islands")
    color=np.array([145,82,81] if strength=="soft" else [126,66,69],dtype=float)
    result=src.copy();result[:,:,:3]=np.clip(np.rint(src[:,:,:3]*(1-a[:,:,None])+color*a[:,:,None]),0,255).astype(np.uint8)
    if not np.array_equal(result[~allowed],src[~allowed]) or not np.array_equal(result[:,:,3],src[:,:,3]):
        raise AssertionError("Unexpected non-ear texture changes")
    return Image.fromarray(result,"RGBA"),int(np.sum(np.any(result!=src,axis=2)))

def author(project,strength):
    project=project.resolve(strict=True); root=project.parent
    cfg=json.loads(project.read_text()); mf=root/cfg["character"]["asset_manifest"];m=json.loads(mf.read_text())
    original=mf.parent/m["runtime"]["entry"];blob=original.read_bytes()
    if sha(blob)!=PIN or m["runtime"]["sha256"]!=PIN or m["license"]["id"]!="CC0-1.0":raise ValueError("Wrong licensed source")
    magic,version,length,jlen,kind=struct.unpack_from("<4sIII4s",blob)
    if (magic,version,length,kind)!=(b"glTF",2,len(blob),b"JSON"):raise ValueError("Invalid GLB")
    blen,bkind=struct.unpack_from("<I4s",blob,20+jlen)
    if bkind!=b"BIN\0" or len(blob)!=28+jlen+blen:raise ValueError("Invalid BIN")
    doc=json.loads(blob[20:20+jlen]);raw0=blob[28+jlen:];raw=bytearray(raw0)
    if len(doc["buffers"])!=1:raise ValueError("External data not supported")
    im,=(x for x in doc["images"] if x.get("name")==IMAGE);v=doc["bufferViews"][im["bufferView"]]
    off=v.get("byteOffset",0);old=raw0[off:off+v["byteLength"]]
    new,count=draw_ears(Image.open(io.BytesIO(old)),strength)
    buf=io.BytesIO();new.save(buf,format="PNG",compress_level=6);texture=buf.getvalue()
    raw.extend(b"\0"*(-len(raw)%4));idx=len(doc["bufferViews"]);doc["bufferViews"].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(texture)));raw.extend(texture)
    im.update(bufferView=idx,mimeType="image/png")
    if raw[:len(raw0)]!=raw0:raise AssertionError("Original geometry bytes altered")
    doc["buffers"][0]["byteLength"]=len(raw);raw.extend(b"\0"*(-len(raw)%4));js=json.dumps(doc,separators=(",",":"),ensure_ascii=False).encode();js+=b" "*(-len(js)%4)
    result=struct.pack("<4sIII4s",b"glTF",2,28+len(js)+len(raw),len(js),b"JSON")+js+struct.pack("<I4s",len(raw),b"BIN\0")+raw
    target=mf.parent/f"shino-ear-line-{strength}.vrm";outmf=mf.parent/f"ear-line-{strength}.asset.json";outproj=root/f"art-ear-line-{strength}.project.json";report=root/f"art-ear-line-{strength}.receipt.json"
    if any(t.exists() for t in (target,outmf,outproj,report)):raise FileExistsError("Leave earlier candidates intact")
    with target.open("xb") as f:f.write(result)
    m["runtime"].update(entry=target.name,sha256=sha(result));m["provenance"]["author"]+="; Fate Engine (ear contour review)";m["provenance"]["source"]+="; native/tools/author_shino_ear_line_candidate.py"
    write(outmf,m);cfg["character"]["asset_manifest"]=outmf.relative_to(root).as_posix();write(outproj,cfg)
    write(report,dict(source_sha256=PIN,candidate_sha256=sha(result),old_texture_sha256=sha(old),new_texture_sha256=sha(texture),changed_ear_texels=count,other_pixels_and_alpha_exact=True,original_buffer_bytes_preserved=len(raw0),artistic_acceptance=False))
    print(report.read_text())

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__);p.add_argument("project",type=Path);p.add_argument("--strength",choices=("soft","bold"),required=True);a=p.parse_args();author(a.project,a.strength)
