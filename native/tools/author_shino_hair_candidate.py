#!/usr/bin/env python3
"""Reversible CC0 Shino art candidate: authored hair highlight and lower lock width.

The source digest pins the reviewed model; no vertex indexing heuristic is used
on an unrelated asset. Append new data and preserve original buffer bytes.
Only explicitly selected lower front locks may change position. Preserve skin,
UV, normals, hair accessory, face morphs, and scene/recipe.
"""
import argparse
import hashlib
import io
import json
from pathlib import Path
import shutil
import struct

import numpy as np
from PIL import Image

PIN = "7024176ea65503c8c6f23fe7af0917900476920d2c764ef839281fe6dd4e6c7b"
SPEC = "F00_000_Hair_00_spe"
HAIR = "F00_000_Hair_00_HAIR_01"
CLIP = "F00_000_Hair_00_HAIR_02"
FRONT_LOCKS = tuple(range(12,19))


def sha(data):
    return hashlib.sha256(data).hexdigest()


def write_json(p, value):
    p.write_text(json.dumps(value, indent=2, ensure_ascii=False) + "\n")
    return sha(p.read_bytes())


def snapshot(root):
    return {str(p.relative_to(root)): sha(p.read_bytes()) for p in root.rglob("*") if p.is_file()}


def smooth_columns(a, radius=18):
    x=np.arange(-radius,radius+1)
    k=np.exp(-.5*(x/(radius/2.5))**2)
    k/=k.sum()
    return np.convolve(np.pad(a,(radius,radius),mode="reflect"),k,mode="valid")


def paint_band(image):
    a=np.asarray(image)
    g=a[:,:,0].astype(float)/255
    # Use actual authored stripe position, not an inferred new UV island.
    y=np.arange(g.shape[0])
    power=np.maximum(g-.08,0.)
    mass=power.sum(axis=0)
    if np.any(mass<=0):
        raise ValueError("Unexpected empty authored hair highlight column")
    center=(power*y[:,None]).sum(axis=0)/mass
    spread=np.sqrt((power*(y[:,None]-center[None,:])**2).sum(axis=0)/mass)
    center=smooth_columns(center)
    # Broader but less streaky shape: controlled graphic ribbon and soft edges.
    half=np.maximum(16.,smooth_columns(spread)*1.55)
    distance=np.abs(y[:,None]-center[None,:])/half[None,:]
    ribbon=np.clip((1.08-distance)/.24,0,1)
    ribbon=ribbon*ribbon*(3-2*ribbon)
    col=smooth_columns(g.max(0))
    amp=np.clip(.55+.28*col,0,1)
    painted=np.clip(.90*ribbon*amp[None,:]+.10*g,0,1)
    gray=np.rint(painted*255).astype(np.uint8)
    return Image.fromarray(np.dstack((gray,gray,gray,a[:,:,3])),"RGBA")


def author(source,output,mask,lock_width,response,tint,strength):
    source,output=source.resolve(),output.resolve()
    if output.exists() or source==output or source in output.parents:
        raise ValueError("Candidate must be a separate new directory")
    if not 0<=lock_width<=.40 or not 0<=response<=1 or not 0<=strength<=1 or any(not 0<=v<=1 for v in tint):
        raise ValueError("Out-of-range art parameter")
    original=snapshot(source)
    shutil.copytree(source,output)
    live=json.loads((output/"expression-live.project.json").read_bytes())
    neutral=json.loads((output/"expression-neutral.project.json").read_bytes())
    marker=live["character"]
    manifest_path=output/marker["asset_manifest"]
    manifest=json.loads(manifest_path.read_bytes())
    old_asset=manifest_path.parent/manifest["runtime"]["entry"]
    blob=old_asset.read_bytes()
    if sha(blob)!=PIN or manifest["runtime"]["sha256"]!=PIN or manifest["license"]["id"]!="CC0-1.0":
        raise ValueError("Wrong source asset or license")
    magic,version,length,js,kind=struct.unpack_from("<4sIII4s",blob)
    if (magic,version,length,kind)!=(b"glTF",2,len(blob),b"JSON"):
        raise ValueError("Unexpected glTF header")
    size,kind=struct.unpack_from("<I4s",blob,20+js)
    if kind!=b"BIN\0" or len(blob)!=28+js+size:
        raise ValueError("Unexpected GLB chunks")
    doc=json.loads(blob[20:20+js]); source_raw=blob[28+js:]
    raw=bytearray(source_raw)
    if len(doc["buffers"])!=1:
        raise ValueError("Unexpected external glTF buffers")
    def append_view(data,**extra):
        raw.extend(b"\0"*(-len(raw)%4))
        i=len(doc["bufferViews"])
        doc["bufferViews"].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(data),**extra))
        raw.extend(data)
        return i
    def read_accessor(i):
        a=doc["accessors"][i];v=doc["bufferViews"][a["bufferView"]]
        comp={5126:"<f4",5123:"<u2",5125:"<u4"}[a["componentType"]]
        n={"SCALAR":1,"VEC2":2,"VEC3":3,"VEC4":4}[a["type"]]
        if v["buffer"]!=0 or "sparse" in a or a.get("normalized"):
            raise ValueError("Unexpected hair accessor encoding")
        unit=np.dtype(comp).itemsize
        return np.ndarray((a["count"],n),dtype=comp,buffer=source_raw,
            offset=v.get("byteOffset",0)+a.get("byteOffset",0),
            strides=(v.get("byteStride",unit*n),unit))
    mask_receipt=None
    if mask=="painted":
        image,=(im for im in doc["images"] if im.get("name")==SPEC)
        v=doc["bufferViews"][image["bufferView"]]
        offset=v.get("byteOffset",0);old=source_raw[offset:offset+v["byteLength"]]
        original_image=Image.open(io.BytesIO(old)).convert("RGBA")
        new=paint_band(original_image)
        if new.size!=original_image.size or new.getchannel("A").tobytes()!=original_image.getchannel("A").tobytes():
            raise ValueError("UV or alpha was changed")
        sink=io.BytesIO();new.save(sink,format="PNG",compress_level=6);data=sink.getvalue()
        image.update(bufferView=append_view(data),mimeType="image/png")
        mask_receipt=dict(old_sha256=sha(old),new_sha256=sha(data),size=list(new.size))
    lock_receipt=None
    if lock_width:
        mesh=doc["meshes"][2]
        if mesh["name"]!="Hair001.baked" or len(mesh["primitives"])!=48:
            raise ValueError("Unexpected pinned hair topology")
        primitives=mesh["primitives"]
        base_index=primitives[0]["attributes"]["POSITION"]
        if any(p["attributes"]["POSITION"]!=base_index or p.get("targets") for p in primitives):
            raise ValueError("Hair must share a morph-free position stream")
        original_pos=read_accessor(base_index)
        pos=original_pos.copy()
        all_indices=[np.unique(read_accessor(p["indices"]).ravel()) for p in primitives]
        changed_vertex_ids=[]
        for k in FRONT_LOCKS:
            p=primitives[k]
            if doc["materials"][p["material"]]["name"]!=HAIR:
                raise ValueError("Front lock belongs to unexpected material")
            ids=all_indices[k]
            if any(np.intersect1d(ids,other).size for j,other in enumerate(all_indices) if j!=k):
                raise ValueError("Front lock vertices are shared with another strand")
            strand=original_pos[ids].astype(float);uv=read_accessor(p["attributes"]["TEXCOORD_0"])[ids]
            lanes=[]
            authored_u=np.unique(uv[:,0])
            if len(authored_u)!=5 or not np.allclose(np.diff(authored_u),np.diff(authored_u)[0],atol=1e-5):
                raise ValueError("Unexpected authored cross-section spacing")
            # A strand can occupy a smaller UV atlas island (e.g. lock 16),
            # but still has four sides and a duplicated start/end seam.
            for u in authored_u[:-1]:
                sub=np.isclose(uv[:,0],u,atol=1e-5)
                if sub.sum()<4: raise ValueError("Missing authored cross-section UV lane")
                order=np.argsort(uv[sub,1]);v=uv[sub,1][order];coords=strand[sub][order]
                unique=np.unique(v)
                averaged=np.stack([coords[v==i].mean(axis=0) for i in unique])
                lanes.append(np.stack([np.interp(uv[:,1],unique,averaged[:,a]) for a in range(3)],axis=1))
            center=np.mean(lanes,axis=0)
            fade=np.clip((1.43-strand[:,1])/.07,0,1);fade=fade*fade*(3-2*fade)
            delta=(strand-center)*lock_width*fade[:,None]
            norm=np.linalg.norm(delta,axis=1)
            delta*=np.minimum(1.,.0035/np.maximum(norm,1e-9))[:,None]
            # Preserve all upper locks, bangs, accessory and source skin/morph buffers.
            if np.any(np.abs(delta[strand[:,1]>=1.43])>0):
                raise ValueError("Upper hair changed")
            pos[ids]=(strand+delta).astype("<f4")
            changed_vertex_ids.extend(ids[np.any(pos[ids]!=original_pos[ids],axis=1)].tolist())
        changed=np.flatnonzero(np.any(pos!=original_pos,axis=1))
        if set(changed)!=set(changed_vertex_ids) or not len(changed):
            raise ValueError("Unexpected modified vertex set")
        displacement=np.linalg.norm((pos-original_pos)[changed],axis=1)
        if displacement.max()>.00351:
            raise ValueError("Lower hair lock exceeds 3.5mm width displacement")
        view=append_view(pos.astype("<f4").tobytes(),target=34962)
        accessor=dict(doc["accessors"][base_index],bufferView=view,byteOffset=0,
                      min=pos.min(axis=0).astype(float).tolist(),max=pos.max(axis=0).astype(float).tolist())
        new_index=len(doc["accessors"]);doc["accessors"].append(accessor)
        for p in primitives: p["attributes"]["POSITION"]=new_index
        lock_receipt=dict(primitive_indices=list(FRONT_LOCKS),changed_vertices=len(changed),
                          max_displacement_m=float(displacement.max()),untouched_vertices=len(pos)-len(changed))
    if raw[:len(source_raw)]!=source_raw:
        raise ValueError("Original binary data changed")
    if mask_receipt or lock_receipt:
        doc["buffers"][0]["byteLength"]=len(raw);raw.extend(b"\0"*(-len(raw)%4))
        encoded=json.dumps(doc,ensure_ascii=False,separators=(",",":")).encode()
        encoded+=b" "*(-len(encoded)%4)
        result=struct.pack("<4sIII4s",b"glTF",2,28+len(encoded)+len(raw),len(encoded),b"JSON")+encoded+struct.pack("<I4s",len(raw),b"BIN\0")+raw
        asset=manifest_path.parent/"shino-hair-art-review.vrm";asset.write_bytes(result)
        manifest["runtime"].update(entry=asset.name,sha256=sha(result))
        manifest["provenance"]["author"]+="; Fate Engine (hair review)"
        manifest["provenance"]["source"]+="; native/tools/author_shino_hair_candidate.py"
        write_json(manifest_path,manifest)
    profile=json.loads((output/marker["material_profile"]["path"]).read_bytes())
    profile["materials"][HAIR]["hair_band"].update(center=.68,width=.22,softness=.04,strength=strength,
            view_response=response,highlight_tint=tint)
    # The blue clip has its own blue artwork and is not a hair strand. Preserve
    # its authored color and existing depth role for isolated highlight testing.
    profile["materials"][CLIP].pop("hair_band",None)
    name="shino-hair-art-review.material.json";ph=write_json(output/name,profile)
    for proj,p in ((live,"fate.project.json"),(neutral,"hair-neutral.project.json")):
        proj["character"]["material_profile"]={"path":name,"sha256":ph}
        write_json(output/p,proj)
    if snapshot(source)!=original:
        raise ValueError("Original project mutated")
    receipt=dict(source_sha256=PIN,candidate_sha256=manifest["runtime"]["sha256"],
                 original_binary_bytes_preserved=len(source_raw),mask=mask_receipt,
                 lower_locks=lock_receipt,view_response=response,highlight_tint=tint,strength=strength,
                 source_files_unchanged=len(original),visual_acceptance=False)
    write_json(output/"hair-art-receipt.json",receipt);print(json.dumps(receipt))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path);p.add_argument("output",type=Path)
    p.add_argument("--mask",choices=("original","painted"),default="painted")
    p.add_argument("--lock-width",type=float,default=0.)
    p.add_argument("--response",type=float,default=.2)
    p.add_argument("--strength",type=float,default=.38)
    p.add_argument("--tint",type=float,nargs=3,default=[.14,.24,.38])
    a=p.parse_args();author(a.source,a.output,a.mask,a.lock_width,a.response,a.tint,a.strength)
