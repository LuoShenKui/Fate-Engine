#!/usr/bin/env python3
"""Transfer the approved Shino cheek-envelope geometry as a bounded template.

Map the original normalized face-mesh bounds across compatible VRM0 rigs;
never copy vertex indices, source materials, skin, texture or expression slots.
For review only: real rendered camera sweeps and artistic approval remain
required, and nonconforming topology/scale must fail closed.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct

# Bounds from the exact original Shino face POSITION accessor, in metres.
REF_MIN=(-0.108420037,1.3832128,-0.107966982)
REF_MAX=(0.109038241,1.61639857,0.0405164436)
HEAD="J_Bip_C_Head"
def sha(b): return hashlib.sha256(b).hexdigest()
def require(ok,why):
    if not ok: raise ValueError(why)
def smooth(lo,hi,x):
    t=max(0.,min(1.,(x-lo)/(hi-lo)));return t*t*(3.-2.*t)
def band(a,b,c,d,x):return smooth(a,b,x)*(1.-smooth(c,d,x))

def author(source,output,expected):
    blob=source.read_bytes()
    require(sha(blob)==expected,"Unexpected source VRM digest")
    magic,version,total,n,chunk=struct.unpack_from("<4sIII4s",blob)
    require((magic,version,total,chunk)==(b"glTF",2,len(blob),b"JSON"),"Bad VRM GLB header")
    size,kind=struct.unpack_from("<I4s",blob,20+n)
    require(kind==b"BIN\0" and len(blob)==28+n+size,"Unexpected additional chunks")
    doc=json.loads(blob[20:20+n]);raw0=blob[28+n:];raw=bytearray(raw0)
    require(len(doc["buffers"])==1 and "VRM" in doc.get("extensions",{}),"Expected single-buffer VRM0")
    face_ids=[i for i,m in enumerate(doc["materials"]) if m.get("name","").endswith("_Face_00_SKIN")]
    require(len(face_ids)==1,"Expected unique semantic face skin material")
    face_id=face_ids[0];material=doc["materials"][face_id]["name"]
    meshes=[i for i,m in enumerate(doc["meshes"]) if any(p.get("material")==face_id for p in m["primitives"])]
    require(len(meshes)==1,"Face material must be owned by single mesh")
    mi=meshes[0];mesh=doc["meshes"][mi];primitives=mesh["primitives"]
    nodes=[x for x in doc["nodes"] if x.get("name")==HEAD]
    require(len(nodes)==1 and nodes[0].get("scale",[1,1,1])==[1,1,1],"Expected unique unit-scale head")
    positions_ids={p["attributes"]["POSITION"] for p in primitives}
    slots={len(p.get("targets",[])) for p in primitives}
    require(len(positions_ids)==len(slots)==1 and next(iter(slots))>0,"Face primitives must share positions and expression count")
    before=next(iter(slots));ai=next(iter(positions_ids))
    def read(i,columns,fmt):
        a=doc["accessors"][i];v=doc["bufferViews"][a["bufferView"]]
        require("sparse" not in a and v["buffer"]==0,"No sparse/external face accessor")
        require(a["componentType"]=={"f":5126,"H":5123,"I":5125,"B":5121}[fmt],"Wrong component type")
        f=struct.Struct("<"+fmt*columns);stride=v.get("byteStride",f.size)
        start=v.get("byteOffset",0)+a.get("byteOffset",0)
        require(start>=0 and start+max(0,a["count"]-1)*stride+f.size<=len(raw0),"Accessor outside original buffer")
        return [f.unpack_from(raw0,start+i*stride) for i in range(a["count"])]
    pos=read(ai,3,"f")
    require(all(math.isfinite(v) for p in pos for v in p),"Non-finite face geometry")
    lo=tuple(map(min,zip(*pos)));hi=tuple(map(max,zip(*pos)))
    ratios=tuple((h-l)/(rhi-rlo) for l,h,rlo,rhi in zip(lo,hi,REF_MIN,REF_MAX))
    require(all(.65<=s<=1.5 for s in ratios),"Face extent outside calibrated template scale")
    require(abs((lo[0]+hi[0])/2)<.015,"Face mesh is not model-space centred")
    face=set();protected=set()
    for p in primitives:
        i=p["indices"];fmt={5125:"I",5123:"H",5121:"B"}[doc["accessors"][i]["componentType"]]
        (face if p["material"]==face_id else protected).update(r[0] for r in read(i,1,fmt))
    require(all(0<=i<len(pos) for i in face|protected),"Vertex index outside face mesh")
    key=lambda p:tuple(round(v,6) for v in p)
    excluded={key(pos[i]) for i in protected}
    ref=lambda p:tuple(rlo+(v-l)/s for v,l,s,rlo in zip(p,lo,ratios,REF_MIN))
    def append(values):
        raw.extend(b"\0"*(-len(raw)%4));start=len(raw)
        raw.extend(b"".join(struct.pack("<3f",*d) for d in values))
        view=len(doc["bufferViews"]);doc["bufferViews"].append(dict(buffer=0,byteOffset=start,byteLength=len(raw)-start))
        i=len(doc["accessors"]);doc["accessors"].append(dict(bufferView=view,componentType=5126,count=len(values),type="VEC3",min=list(map(min,zip(*values))),max=list(map(max,zip(*values)))))
        return i
    zero=append([(0.,0.,0.)]*len(pos))
    names=mesh.setdefault("extras",{}).setdefault("targetNames",[f"original-{i}" for i in range(before)])
    require(len(names)==before,"Face expression names mismatch")
    occupied=set();bindings=[];stats={}
    for side,sign in (("left",-1),("right",1)):
        name=f"NPR review - near cheek at {side} three-quarter"
        require(name not in names,"Template already authored on this asset")
        height=(1.419,1.450,1.483,1.516) if side=="right" else (1.413,1.432,1.447,1.468)
        deltas=[]
        for i,p in enumerate(pos):
            x,y,z=ref(p)
            w=band(.040,.061,.092,.110,sign*x)*band(*height,y)*band(-.104,-.086,-.028,.004,z) if i in face and key(p) not in excluded else 0.
            deltas.append(tuple(v*w*s for v,s in zip((-sign*.0038,.00075,-.0014),ratios)))
        active={i for i,d in enumerate(deltas) if any(d)}
        require(len(active)>=20 and len({key(pos[i]) for i in active})>=15 and not (active&protected or active&occupied),"Insufficient or overlapping safe cheek region")
        occupied|=active
        peak=max(math.sqrt(sum(v*v for v in d)) for d in deltas)
        require(.0015<peak<.006,"Template exceeds review displacement budget")
        idx=append(deltas);names.append(name)
        if "weights" in mesh:mesh["weights"].append(0)
        for p in primitives:p["targets"].append({"POSITION":idx if p["material"]==face_id else zero})
        for node in doc["nodes"]:
            if node.get("mesh")==mi and "weights" in node:node["weights"].append(0)
        bindings.append(dict(target=name,head=HEAD,yaw_degrees=-52 if side=="left" else 47,pitch_degrees=23,
            yaw_radius_degrees=24 if side=="left" else 21,pitch_radius_degrees=40 if side=="left" else 31,peak_weight=.65 if side=="left" else 1))
        stats[side]=dict(vertices=len(active),displacement_mm=peak*1000)
    doc["buffers"][0]["byteLength"]=len(raw);enc=json.dumps(doc,separators=(",",":"),ensure_ascii=False).encode();enc+=b" "*(-len(enc)%4)
    derived=struct.pack("<4sIII4s",b"glTF",2,28+len(enc)+len(raw),len(enc),b"JSON")+enc+struct.pack("<I4s",len(raw),b"BIN\0")+raw
    require(raw[:len(raw0)]==raw0 and sha(source.read_bytes())==expected,"Input mutation")
    output.mkdir()
    (output/"normalized-cheek.vrm").write_bytes(derived)
    receipt=dict(source_sha256=expected,derived_sha256=sha(derived),material=material,original_target_slots=before,
        original_binary_bytes_preserved=len(raw0),protected_nonface_indices=len(protected),face_extent_m=tuple(h-l for h,l in zip(hi,lo)),
        scale=ratios,stats=stats,bindings=bindings,visual_acceptance=False)
    (output/"template-receipt.json").write_text(json.dumps(receipt,indent=2)+"\n");print(json.dumps(receipt))
if __name__=="__main__":
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("source",type=Path);a.add_argument("output",type=Path);a.add_argument("--source-sha256",required=True);p=a.parse_args();author(p.source,p.output,p.source_sha256)
