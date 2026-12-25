#!/usr/bin/env python3
"""Author a flat satin bow on Shino’s pinned accessory UV atlas.
Preserve mesh, rig, morphs, alpha and all non-bow atlas islands.
"""
import argparse, hashlib, io, json, struct
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw

PIN="347c7aa3e69fcbf6f6f2e7bac845b7ab34069dc27572dae5308031fda0f1c45f"
IMAGE="F00_001_Accessory_01"

def sha(b):return hashlib.sha256(b).hexdigest()

def write(p,value):
    with p.open("x") as f:f.write(json.dumps(value,indent=2,ensure_ascii=False)+"\n")

def paint(image,style):
    src=np.array(image.convert("RGBA"));assert image.size==(256,256)
    yy,xx=np.mgrid[:256,:256]
    # Measured from original atlas: left/right loops and central knot,
    # plus the two lower tails. The unrelated strip and dark padding stay exact.
    allowed=((((xx>=56)&(xx<=132))|((xx>=133)&(xx<=207)))&(yy>=101)&(yy<=240)) | ((xx>=106)&(xx<=151)&(yy<=99)) | ((yy>=189)&((xx<=67)|(xx>=192)))
    active=allowed&(src[:,:,1]>84)
    result=src.copy()
    # Preserve the original antialiased dark contour; compress the blotchy
    # cyan highlights into a single broad fabric tone before adding pen folds.
    v=np.minimum(src[:,:,1].astype(float),143)
    t=np.clip((v-84)/59,0,1)
    base=np.array([30,132,176] if style in ("satin","ribbon") else [42,117,163])
    edge=np.array([28,85,135])
    tone=edge+(base-edge)*t[:,:,None]
    result[:,:,:3][active]=np.rint(tone[active]).astype(np.uint8)
    masks=[]
    def shape(points,color):
        z=4;m=Image.new("L",(256*z,256*z));d=ImageDraw.Draw(m)
        d.polygon([(int(x*z),int(y*z)) for x,y in points],fill=255)
        masks.append((np.asarray(m.resize((256,256),Image.Resampling.LANCZOS),dtype=float)/255,color))
    highlight=[52,157,192] if style=="satin" else [74,179,207] if style=="ribbon" else [65,139,185]
    shade=[23,93,142] if style=="satin" else [23,67,119] if style=="ribbon" else [30,82,130]
    # Long tapered fold silhouettes point toward the knot instead of
    # scattered specular patches. These remain attached through skinning.
    shape([(63,118),(79,118),(96,126),(116,142),(124,157),(113,148),(97,136),(80,129),(65,127)],highlight)
    shape([(197,119),(182,118),(165,126),(148,142),(139,158),(150,149),(170,135),(183,129),(195,127)],highlight)
    shape([(62,172),(81,172),(100,166),(125,150),(115,166),(93,180),(73,184),(62,182)],shade)
    shape([(201,172),(181,172),(164,166),(137,150),(148,165),(170,180),(190,184),(201,182)],shade)
    shape([(120,7),(132,7),(138,19),(136,37),(128,41),(119,32)],highlight)
    shape([(115,48),(129,50),(142,46),(137,57),(128,60),(117,56)],shade)
    shape([(32,202),(35,204),(44,223),(48,240),(41,239),(33,222)],highlight)
    shape([(222,202),(218,205),(209,223),(205,240),(212,239),(220,222)],highlight)
    if style=="ribbon":
        # Clear anime fabric fold blocks, tapering into the knot. Keep
        # the hand-drawn asymmetry of the underlying mesh/UV silhouette.
        shape([(61,113),(87,112),(110,126),(126,150),(112,139),(92,127),(65,123)],highlight)
        shape([(201,113),(175,112),(152,127),(136,150),(150,137),(172,126),(198,123)],highlight)
        shape([(75,188),(90,177),(111,166),(125,149),(118,174),(103,185),(86,195)],shade)
        shape([(188,187),(173,178),(151,165),(137,149),(145,173),(159,186),(179,194)],shade)
    for w,c in masks:
        w*=active
        result[:,:,:3]=np.clip(np.rint(result[:,:,:3]*(1-w[:,:,None])+np.array(c)*w[:,:,None]),0,255).astype(np.uint8)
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
    im,=(x for x in doc["images"] if x.get("name")==IMAGE)
    # Reject shared atlases: the only base-color consumer must be the bow.
    image_index=doc["images"].index(im)
    tex_ids={i for i,t in enumerate(doc["textures"]) if t.get("source")==image_index}
    users={v["name"] for v in doc["materials"] if v.get("pbrMetallicRoughness",{}).get("baseColorTexture",{}).get("index") in tex_ids}
    if users!={"F00_001_01_AccessoryNeck_01_CLOTH"}:raise ValueError("Unexpected bow atlas consumers")
    view=doc["bufferViews"][im["bufferView"]];off=view.get("byteOffset",0);old=raw0[off:off+view["byteLength"]]
    img,count=paint(Image.open(io.BytesIO(old)),style);buf=io.BytesIO();img.save(buf,format="PNG",compress_level=6);new=buf.getvalue()
    raw.extend(b"\0"*(-len(raw)%4));idx=len(doc["bufferViews"]);doc["bufferViews"].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(new)));raw.extend(new);im.update(bufferView=idx,mimeType="image/png")
    assert raw[:len(raw0)]==raw0
    doc["buffers"][0]["byteLength"]=len(raw);raw.extend(b"\0"*(-len(raw)%4));js=json.dumps(doc,separators=(",",":"),ensure_ascii=False).encode();js+=b" "*(-len(js)%4)
    result=struct.pack("<4sIII4s",b"glTF",2,28+len(js)+len(raw),len(js),b"JSON")+js+struct.pack("<I4s",len(raw),b"BIN\0")+raw
    asset=mf.parent/f"shino-bow-fold-{style}.vrm";outmf=mf.parent/f"bow-fold-{style}.asset.json";proj=root/f"art-bow-fold-{style}.project.json";receipt=root/f"art-bow-fold-{style}.receipt.json"
    if any(x.exists() for x in (asset,outmf,proj,receipt)):raise FileExistsError("Keep previous review candidates")
    with asset.open("xb") as f:f.write(result)
    m["runtime"].update(entry=asset.name,sha256=sha(result));m["provenance"]["author"]+="; Fate Engine (bow-fold art)";m["provenance"]["source"]+="; native/tools/author_shino_bow_fold_candidate.py"
    write(outmf,m);cfg["character"]["asset_manifest"]=outmf.relative_to(root).as_posix();write(proj,cfg)
    write(receipt,dict(source_sha256=PIN,candidate_sha256=sha(result),old_texture_sha256=sha(old),new_texture_sha256=sha(new),changed_bow_texels=count,other_pixels_and_alpha_exact=True,original_buffer_bytes_preserved=len(raw0),artistic_acceptance=False))
    print(receipt.read_text())

if __name__=="__main__":
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("project",type=Path);a.add_argument("--style",choices=("satin","muted","ribbon"),required=True);p=a.parse_args();author(p.project,p.style)
