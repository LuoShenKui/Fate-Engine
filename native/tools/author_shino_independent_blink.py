#!/usr/bin/env python3
"""Derive an exact author-expression subset for the pinned CC0 face review.

Keep the original joy deltas only where the actual authored blink has no
position or normal deformation. The runtime validates that contract separately.
No arbitrary mouth geometry, no changed source vertices or expression clips.
"""
import argparse
import json
from pathlib import Path
import shutil
import struct

import numpy as np
from author_shino_hair_candidate import sha, snapshot, write_json

PIN="f401ae96f1b34fc4f108cb8106deec88e5e6806db5f88171620f6dc29b23758c"
NAME="JoyMouthPreserve"


def author(source,output):
    source,output=source.resolve(),output.resolve()
    if output.exists() or source==output or source in output.parents:
        raise ValueError("Candidate must be a separate new directory")
    before=snapshot(source)
    shutil.copytree(source,output)
    project=json.loads((output/"fate.project.json").read_bytes())
    marker=project["character"]
    mp=output/marker["asset_manifest"]
    manifest=json.loads(mp.read_bytes())
    original=mp.parent/manifest["runtime"]["entry"]
    blob=original.read_bytes()
    if sha(blob)!=PIN or manifest["runtime"]["sha256"]!=PIN or manifest["license"]["id"]!="CC0-1.0":
        raise ValueError("Expected exact reviewed CC0 Shino face asset")
    magic,version,length,js,kind=struct.unpack_from("<4sIII4s",blob)
    if (magic,version,length,kind)!=(b"glTF",2,len(blob),b"JSON"):
        raise ValueError("Unexpected GLB header")
    size,kind=struct.unpack_from("<I4s",blob,20+js)
    if kind!=b"BIN\0" or len(blob)!=28+js+size:
        raise ValueError("Unexpected GLB chunks")
    d=json.loads(blob[20:20+js]);source_raw=blob[28+js:];raw=bytearray(source_raw)
    if len(d["buffers"])!=1: raise ValueError("Unexpected external GLB buffer")
    groups=d["extensions"]["VRM"]["blendShapeMaster"]["blendShapeGroups"]
    def authored(preset):
        group,=(g for g in groups if g.get("presetName")==preset)
        bind,=group["binds"]
        if bind["weight"]!=100 or group.get("materialValues") or group.get("isBinary",False):
            raise ValueError("Expected a continuous full-weight geometry author group")
        return bind
    joy,blink=authored("joy"),authored("blink")
    if joy["mesh"]!=blink["mesh"] or joy["mesh"]!=0 or joy["index"]!=2 or blink["index"]!=12:
        raise ValueError("Unexpected reviewed author's face mapping")
    mesh=d["meshes"][joy["mesh"]]
    if mesh["name"]!="Face.baked" or len(mesh["primitives"])!=10:
        raise ValueError("Unexpected reviewed face topology")
    if any(g.get("name")==NAME for g in groups):raise ValueError("Duplicate preserve group")
    names=mesh["extras"]["targetNames"]
    pos_index=mesh["primitives"][0]["attributes"]["POSITION"]
    ji,bi=joy["index"],blink["index"]
    jt,bt=mesh["primitives"][0]["targets"][ji],mesh["primitives"][0]["targets"][bi]
    if len(names)!=43 or any(p["attributes"]["POSITION"]!=pos_index or
         len(p["targets"])!=len(names) or p["targets"][ji]!=jt or p["targets"][bi]!=bt
         for p in mesh["primitives"]):
        raise ValueError("Face material splits do not share the exact authored streams")
    def read(i):
        a=d["accessors"][i];v=d["bufferViews"][a["bufferView"]]
        if (a["componentType"]!=5126 or a["type"]!="VEC3" or a.get("normalized") or
            a.get("sparse") or v["buffer"]!=0 or v.get("byteStride",12)!=12):
            raise ValueError("Expected embedded dense vec3 delta")
        offset=v.get("byteOffset",0)+a.get("byteOffset",0)
        return np.frombuffer(source_raw,dtype="<f4",count=a["count"]*3,offset=offset).reshape(-1,3)
    positions=read(pos_index)
    vertices=len(positions)
    def read_indices(i):
        a=d["accessors"][i];v=d["bufferViews"][a["bufferView"]]
        kinds={5121:"u1",5123:"<u2",5125:"<u4"}
        if a["componentType"] not in kinds or a["type"]!="SCALAR" or v["buffer"]!=0 or a.get("sparse"):
            raise ValueError("Expected embedded unsigned scalar indices")
        offset=v.get("byteOffset",0)+a.get("byteOffset",0)
        return np.frombuffer(source_raw,dtype=kinds[a["componentType"]],count=a["count"],offset=offset)
    mouth_ids=[];eye_ids=[]
    for primitive in mesh["primitives"]:
        name=d["materials"][primitive["material"]]["name"]
        if name=="F00_000_00_FaceMouth_00_FACE":mouth_ids.extend(read_indices(primitive["indices"]))
        elif "Eye" in name or "Brow" in name:eye_ids.extend(read_indices(primitive["indices"]))
    if not mouth_ids or not eye_ids:raise ValueError("Expected authored mouth and eye material regions")
    mouth_ids=np.unique(mouth_ids);eye_ids=np.unique(eye_ids)
    mouth_top=float(positions[mouth_ids,1].max());eye_bottom=float(positions[eye_ids,1].min())
    if eye_bottom-mouth_top<.01:raise ValueError("Anatomical regions lack a safe separating band")
    lower_cut=(mouth_top+eye_bottom)*.5
    def deltas(target):
        out={}
        for key in ("POSITION","NORMAL"):
            v=read(target[key]) if key in target else np.zeros((vertices,3),dtype="<f4")
            if len(v)!=vertices or not np.isfinite(v).all():raise ValueError("Invalid delta stream")
            out[key]=v
        return out
    j,z=deltas(jt),deltas(bt)
    joy_support=np.any(j["POSITION"]!=0,axis=1)|np.any(j["NORMAL"]!=0,axis=1)
    blink_support=np.any(z["POSITION"]!=0,axis=1)|np.any(z["NORMAL"]!=0,axis=1)
    exclusive=joy_support&~blink_support
    # Initial all-exclusive diagnostic also moved brow/upper cheek pixels.
    # Keep only the real lower face separated from the author's eye slots.
    # This remains an exact binary subset and never invents a scaled delta.
    keep=exclusive&(positions[:,1]<lower_cut)
    if np.any(keep[eye_ids]) or not np.array_equal(keep[mouth_ids],exclusive[mouth_ids]):
        raise ValueError("Lower-face preservation must retain authored mouth and exclude eyes")
    if not (joy_support.sum()==1538 and blink_support.sum()==737 and exclusive.sum()==802 and keep.sum()==692):
        raise ValueError("Unexpected reviewed delta support")
    target={}
    for key,src in j.items():
        data=np.where(keep[:,None],src,np.float32(0)).astype("<f4")
        if np.any(data[blink_support]!=0) or not np.array_equal(data[keep],src[keep]):
            raise ValueError("Preserve delta is not an independent exact subset")
        raw.extend(b"\0"*(-len(raw)%4));view=len(d["bufferViews"])
        payload=data.tobytes()
        d["bufferViews"].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(payload),target=34962))
        raw.extend(payload)
        a=dict(bufferView=view,byteOffset=0,type="VEC3",componentType=5126,count=vertices,normalized=False)
        if key=="POSITION":a.update(min=data.min(axis=0).astype(float).tolist(),max=data.max(axis=0).astype(float).tolist())
        target[key]=len(d["accessors"]);d["accessors"].append(a)
    index=len(names);names.append(NAME)
    for primitive in mesh["primitives"]:primitive["targets"].append(dict(target))
    if "weights" in mesh: mesh["weights"].append(0)
    for node in d["nodes"]:
        if node.get("mesh")==joy["mesh"] and "weights" in node:node["weights"].append(0)
    groups.append(dict(name=NAME,presetName="unknown",binds=[dict(mesh=joy["mesh"],index=index,weight=100)],
                       materialValues=[],isBinary=False))
    if raw[:len(source_raw)]!=source_raw:raise ValueError("Source binary changed")
    d["buffers"][0]["byteLength"]=len(raw)
    raw.extend(b"\0"*(-len(raw)%4))
    encoded=json.dumps(d,separators=(",",":"),ensure_ascii=False).encode();encoded+=b" "*(-len(encoded)%4)
    result=(struct.pack("<4sIII4s",b"glTF",2,28+len(encoded)+len(raw),len(encoded),b"JSON")+encoded+
            struct.pack("<I4s",len(raw),b"BIN\0")+raw)
    asset=mp.parent/"shino-authored-independent-blink.vrm";asset.write_bytes(result)
    manifest["runtime"].update(entry=asset.name,sha256=sha(result))
    manifest["provenance"]["author"]+="; Fate Engine (independent author-expression review)"
    manifest["provenance"]["source"]+="; native/tools/author_shino_independent_blink.py"
    write_json(mp,manifest)
    # Live authored sample uses original timing; fixed front comparison starts
    # a stronger smile and one blink centred around the front-angle HD sample.
    conservative=json.loads(json.dumps(project))
    project["character"]["facial_presentation"]["blink"]["preserve_expression"]="custom:"+NAME
    write_json(output/"fate.project.json",project)
    write_json(output/"blink-conservative.project.json",conservative)
    for name,source_project in (("blink-front-preserve",project),("blink-front-conservative",conservative)):
        variant=json.loads(json.dumps(source_project))
        face=variant["character"]["facial_presentation"]
        face["expression"]["weight"]=.65
        face["blink"]["period_seconds"]=1.35
        write_json(output/(name+".project.json"),variant)
    if snapshot(source)!=before:raise ValueError("Source project changed")
    receipt=dict(source_sha256=PIN,candidate_sha256=sha(result),original_binary_bytes_preserved=len(source_raw),
                 mesh=joy["mesh"],primitives=len(mesh["primitives"]),vertices=vertices,joy_index=ji,blink_index=bi,
                 preserve_index=index,joy_support=int(joy_support.sum()),blink_support=int(blink_support.sum()),
                 overlap=int((joy_support&blink_support).sum()),exclusive_support=int(exclusive.sum()),preserve_support=int(keep.sum()),
                 mouth_top_m=mouth_top,eye_bottom_m=eye_bottom,lower_face_cut_m=lower_cut,
                 source_files_unchanged=len(before),visual_acceptance=False)
    write_json(output/"independent-blink-receipt.json",receipt);print(json.dumps(receipt))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path);p.add_argument("output",type=Path)
    a=p.parse_args();author(a.source,a.output)
