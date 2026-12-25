#!/usr/bin/env python3
"""Create a reversible CC0 Shino hair-ink texture candidate using existing UV art.

Only the two original grayscale hair albedo atlases change. Original geometry,
bone maps, alpha, face expressions, accessory texture and signed scene stay intact.
New manifest and project files are written alongside the approved source.
"""
import argparse, hashlib, io, json, struct
from pathlib import Path
import numpy as np
from PIL import Image

PIN="aabae3de5e27e5d76d2cfca4a2e4a8b8bec5064b2bf0b301c049d3e741066b04"
TARGETS={"F00_000_HairBack_00":(1024,1024),"F00_000_Hair_00_01":(512,1024)}
PALETTES={"soft":[168,196,221,249,255],"bold":[120,166,208,247,255]}

def sha(data):
    return hashlib.sha256(data).hexdigest()

def write(p,d):
    with p.open("x") as f:f.write(json.dumps(d,ensure_ascii=False,indent=2)+"\n")

def author(project, strength):
    project=project.resolve(strict=True); root=project.parent
    p=json.loads(project.read_text()); manifest=root/p["character"]["asset_manifest"]
    m=json.loads(manifest.read_text()); original=manifest.parent/m["runtime"]["entry"]
    blob=original.read_bytes()
    if sha(blob)!=PIN or m["runtime"]["sha256"]!=PIN or m["license"]["id"]!="CC0-1.0":
        raise ValueError("Expected pinned licensed Shino asset")
    magic,version,length,jlen,kind=struct.unpack_from("<4sIII4s",blob)
    if (magic,version,length,kind)!=(b"glTF",2,len(blob),b"JSON"):raise ValueError("Invalid GLB")
    blen,bkind=struct.unpack_from("<I4s",blob,20+jlen)
    if bkind!=b"BIN\0" or len(blob)!=28+jlen+blen:raise ValueError("Invalid BIN")
    doc=json.loads(blob[20:20+jlen]);raw0=blob[28+jlen:];raw=bytearray(raw0)
    if len(doc["buffers"])!=1:raise ValueError("External data not supported")
    target_asset=manifest.parent/f"shino-hair-ink-{strength}.vrm"
    target_manifest=manifest.parent/f"hair-ink-{strength}.asset.json"
    target_project=root/f"art-hair-ink-{strength}.project.json"
    report=root/f"art-hair-ink-{strength}.receipt.json"
    if any(x.exists() for x in (target_asset,target_manifest,target_project,report)):
        raise FileExistsError("Leave existing candidate intact")
    details=[]
    for name,size in TARGETS.items():
        image,=(x for x in doc["images"] if x.get("name")==name)
        view=doc["bufferViews"][image["bufferView"]]
        if view["buffer"]!=0:raise ValueError("Unexpected external texture")
        offset=view.get("byteOffset",0);old=raw0[offset:offset+view["byteLength"]]
        im=Image.open(io.BytesIO(old)).convert("RGBA")
        a=np.array(im)
        if im.size!=size or not np.array_equal(a[:,:,0],a[:,:,1]) or not np.array_equal(a[:,:,0],a[:,:,2]):
            raise ValueError("Unexpected original grayscale hair atlas")
        out=a.copy(); gray=np.rint(np.interp(a[:,:,0],[207,220,235,248,255],PALETTES[strength])).astype(np.uint8)
        out[:,:,:3]=gray[:,:,None]
        if not np.array_equal(out[:,:,3],a[:,:,3]):raise AssertionError("Alpha altered")
        buf=io.BytesIO();Image.fromarray(out,"RGBA").save(buf,format="PNG",compress_level=6);texture=buf.getvalue()
        raw.extend(b"\0"*(-len(raw)%4));index=len(doc["bufferViews"])
        doc["bufferViews"].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(texture)))
        raw.extend(texture);image.update(bufferView=index,mimeType="image/png")
        details.append(dict(name=name,original_sha256=sha(old),candidate_sha256=sha(texture),size=size,
                            changed_visible_pixels=int(np.sum((a[:,:,0]!=gray)&(a[:,:,3]>0))),alpha_exact=True))
    if raw[:len(raw0)]!=raw0:raise AssertionError("Original geometry bytes altered")
    doc["buffers"][0]["byteLength"]=len(raw);raw.extend(b"\0"*(-len(raw)%4))
    js=json.dumps(doc,separators=(",",":"),ensure_ascii=False).encode();js+=b" "*(-len(js)%4)
    result=struct.pack("<4sIII4s",b"glTF",2,28+len(js)+len(raw),len(js),b"JSON")+js+struct.pack("<I4s",len(raw),b"BIN\0")+raw
    with target_asset.open("xb") as f:f.write(result)
    m["runtime"].update(entry=target_asset.name,sha256=sha(result))
    m["provenance"]["author"]+="; Fate Engine (hair ink review)"
    m["provenance"]["source"]+="; native/tools/author_shino_hair_ink_candidate.py"
    write(target_manifest,m)
    p["character"]["asset_manifest"]=target_manifest.relative_to(root).as_posix()
    write(target_project,p)
    if sha(original.read_bytes())!=PIN:raise AssertionError("Pinned source altered")
    write(report,dict(source_sha256=PIN,candidate_sha256=sha(result),strength=strength,texture_changes=details,
                      original_buffer_bytes_preserved=len(raw0),artistic_acceptance=False))
    print(report.read_text())

if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument("project",type=Path);ap.add_argument("--strength",choices=PALETTES,required=True)
    args=ap.parse_args();author(args.project,args.strength)
