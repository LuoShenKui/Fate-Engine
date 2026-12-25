#!/usr/bin/env python3
"""Reversible art-only Shino iris, sclera and mouth cel review.

Current CC0 hair-art mesh pin; preserve authored UV, alpha, face morphs and
bones. Replace only selected embedded images; the real native project remains
the verification entry point. No invented eye geometry or expression frames.
"""
import argparse
import io
import json
from pathlib import Path
import shutil
import struct

import numpy as np
from PIL import Image
from author_shino_hair_candidate import sha, snapshot, write_json

PIN="a4315e63a938a9a23bd15b256c1267b315447cab834dfbf5e5691bd0733bde25"
IRIS="F00_000_EyeIris_00"
WHITE="F00_000_EyeWhite_00"
MOUTH="F00_000_FaceMouth_00"


def recolor_iris(img):
    src=np.asarray(img);rgba=src.copy()
    if img.size!=(1024,512): raise ValueError("Unexpected pinned iris atlas")
    # Preserve the two authored elliptical alpha islands and their original
    # pupil center. The palette retains the original warm amber identity,
    # but replaces a bright bottom bloom with simple inked value shapes.
    for half in (0,1):
        a=src[:,half*512:(half+1)*512,:]
        y,x=np.mgrid[:512,:512]
        yy,xx=np.where(a[:,:,3]>=128)
        if (xx.min(),xx.max(),yy.min(),yy.max())!=(138,373,124,388):
            raise ValueError("Unexpected authored iris shape")
        dx=(x-255.5)/117.5;dy=(y-256.)/132.
        r=np.hypot(dx,dy)
        # Slightly scalloped darker inner iris and dark contour; no
        # unbounded procedural glitter or extra catchlight geometry.
        angle=np.arctan2(dy,dx)
        # Color zones with small curved edges, like drawn iris cels.
        dark=np.array([43.,37.,55.]); upper=np.array([72.,60.,82.])
        middle=np.array([132.,93.,79.]); lower=np.array([204.,139.,61.])
        gold=np.array([242.,191.,99.]); outer=np.array([38.,28.,36.])
        t=dy+.08*np.cos(5*angle)
        colors=np.broadcast_to(middle,(512,512,3)).copy()
        colors[t<-.16]=upper; colors[t<-.52]=dark
        colors[t>.28]=lower; colors[t>.64]=gold
        # The original striations softly influence internal rings but do
        # not preserve its photographic smooth bloom.
        radial=(1-np.clip((r-.55)/.28,0,1))*.1
        base=colors*(1-radial[...,None])+a[:,:,:3]*radial[...,None]
        rim=np.clip((r-.83)/.075,0,1);rim=rim*rim*(3-2*rim)
        base=base*(1-rim[...,None])+outer*rim[...,None]
        pupil=np.sqrt((dx/.34)**2+(dy/.46)**2)
        inside=np.clip((1.08-pupil)/.09,0,1)
        inside=inside*inside*(3-2*inside)
        pupil_color=np.array([27.,23.,34.])
        base=base*(1-inside[...,None])+pupil_color*inside[...,None]
        rgba[:,half*512:(half+1)*512,:3]=np.uint8(np.clip(np.rint(base),0,255))
    return Image.fromarray(rgba,"RGBA")


def recolor_white(img):
    a=np.asarray(img);rgba=a.copy()
    l=(.2126*a[:,:,0]+.7152*a[:,:,1]+.0722*a[:,:,2])
    # Preserve authored upper-sclera shadow, but group the continuous
    # photographic warm ramp into three quiet anime values.
    palette=np.array([[220,206,205],[241,232,229],[255,250,246]],float)
    idx=np.digitize(l,[213.,239.])
    base=palette[idx]*.88+a[:,:,:3]*.12
    rgba[:,:,:3]=np.uint8(np.clip(np.rint(base),0,255))
    return Image.fromarray(rgba,"RGBA")


def recolor_mouth(img):
    a=np.asarray(img);rgba=a.copy()
    # Pinned atlas contains teeth, tongue, palate and mouth cavity.
    rgb=a[:,:,:3].astype(float);r,g,b=np.moveaxis(rgb,2,0)
    pale=(rgb.max(axis=2)-rgb.min(axis=2)<40)&(r>145)
    # Color-based zones preserve the authored UV region boundaries.
    palette=np.array([[82,35,48],[131,52,62],[189,82,95],[230,143,143]],float)
    idx=np.digitize(r,[119,164,213])
    base=palette[idx]*.88+rgb*.12
    l=rgb.mean(axis=2)
    teeth=np.where((l>220)[...,None],np.array([246,237,223]),np.array([209,195,190]))
    base=np.where(pale[...,None],teeth*.9+rgb*.1,base)
    rgba[:,:,:3]=np.uint8(np.clip(np.rint(base),0,255))
    return Image.fromarray(rgba,"RGBA")


def author(source,output,scope):
    source,output=source.resolve(),output.resolve()
    if output.exists() or source==output or source in output.parents:
        raise ValueError("Candidate must be a separate new project")
    before=snapshot(source)
    shutil.copytree(source,output)
    live=json.loads((output/"fate.project.json").read_bytes())
    neutral=json.loads((output/"hair-neutral.project.json").read_bytes())
    marker=live["character"]
    mp=output/marker["asset_manifest"]
    manifest=json.loads(mp.read_bytes())
    original=mp.parent/manifest["runtime"]["entry"]
    blob=original.read_bytes()
    if sha(blob)!=PIN or manifest["runtime"]["sha256"]!=PIN or manifest["license"]["id"]!="CC0-1.0":
        raise ValueError("Expected exact reviewed CC0 Shino hair asset")
    magic,version,length,js,kind=struct.unpack_from("<4sIII4s",blob)
    if (magic,version,length,kind)!=(b"glTF",2,len(blob),b"JSON"):
        raise ValueError("Unexpected GLB header")
    size,kind=struct.unpack_from("<I4s",blob,20+js)
    if kind!=b"BIN\0" or len(blob)!=28+js+size:
        raise ValueError("Unexpected GLB chunks")
    d=json.loads(blob[20:20+js]);source_raw=blob[28+js:];raw=bytearray(source_raw)
    if len(d["buffers"])!=1: raise ValueError("Unexpected external image data")
    transforms={}
    if scope in ("eyes","both"): transforms.update({IRIS:recolor_iris,WHITE:recolor_white})
    if scope in ("mouth","both"): transforms[MOUTH]=recolor_mouth
    evidence=[]
    for name,transform in transforms.items():
        im,=(i for i in d["images"] if i.get("name")==name)
        view=d["bufferViews"][im["bufferView"]]
        if view["buffer"]!=0:raise ValueError("Unexpected image buffer")
        o=view.get("byteOffset",0);old=source_raw[o:o+view["byteLength"]]
        old_img=Image.open(io.BytesIO(old)).convert("RGBA");new=transform(old_img)
        if new.size!=old_img.size or new.getchannel("A").tobytes()!=old_img.getchannel("A").tobytes():
            raise ValueError("Authored UV dimensions or alpha changed")
        sink=io.BytesIO();new.save(sink,format="PNG",compress_level=6);data=sink.getvalue()
        raw.extend(b"\0"*(-len(raw)%4)); idx=len(d["bufferViews"])
        d["bufferViews"].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(data)));raw.extend(data)
        im.update(bufferView=idx,mimeType="image/png")
        evidence.append(dict(name=name,old_sha256=sha(old),new_sha256=sha(data),size=list(new.size)))
    if raw[:len(source_raw)]!=source_raw:raise ValueError("Original geometry bytes changed")
    d["buffers"][0]["byteLength"]=len(raw);raw.extend(b"\0"*(-len(raw)%4))
    encoded=json.dumps(d,separators=(",",":"),ensure_ascii=False).encode();encoded+=b" "*(-len(encoded)%4)
    result=struct.pack("<4sIII4s",b"glTF",2,28+len(encoded)+len(raw),len(encoded),b"JSON")+encoded+struct.pack("<I4s",len(raw),b"BIN\0")+raw
    asset=mp.parent/"shino-face-detail-review.vrm";asset.write_bytes(result)
    manifest["runtime"].update(entry=asset.name,sha256=sha(result))
    manifest["provenance"]["author"]+="; Fate Engine (face-detail review)"
    manifest["provenance"]["source"]+="; native/tools/author_shino_face_detail_candidate.py"
    write_json(mp,manifest)
    write_json(output/"face-neutral.project.json",neutral)
    if snapshot(source)!=before:raise ValueError("Original project changed")
    receipt=dict(source_sha256=PIN,candidate_sha256=sha(result),scope=scope,original_binary_bytes_preserved=len(source_raw),
        texture_changes=evidence,source_files_unchanged=len(before),visual_acceptance=False)
    write_json(output/"face-detail-receipt.json",receipt);print(json.dumps(receipt))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path);p.add_argument("output",type=Path)
    p.add_argument("--scope",choices=("eyes","mouth","both"),default="both")
    a=p.parse_args();author(a.source,a.output,a.scope)
