#!/usr/bin/env python3
"""Opt-in analytic face normal transfer, preserving every non-face accessor.

Use measured normalized face bounds and an anime head-envelope normal;
blend only the cheek/forehead skin interior. Eye/lip/ear/seam vertices are
protected, positions, UVs, skin weights, expressions and texture bytes stay
intact. This is a review candidate, not an artistic sign-off.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import numpy as np

def sha(b):return hashlib.sha256(b).hexdigest()
def require(ok,why):
    if not ok:raise ValueError(why)
def smooth(a,b,x):
    t=np.clip((x-a)/(b-a),0.,1.)
    return t*t*(3.-2.*t)
def band(a,b,c,d,x):return smooth(a,b,x)*(1.-smooth(c,d,x))

def author(source,output,expected,strength):
    original=source.read_bytes();require(sha(original)==expected,"Unexpected source digest")
    require(math.isfinite(strength) and 0<strength<=.9,"Invalid transfer strength")
    tag,v,total,n,kind=struct.unpack_from("<4sIII4s",original)
    require((tag,v,total,kind)==(b"glTF",2,len(original),b"JSON"),"Invalid VRM")
    size,kind=struct.unpack_from("<I4s",original,20+n)
    require(kind==b"BIN\0" and len(original)==28+n+size,"Expected single BIN chunk")
    doc=json.loads(original[20:20+n]);buf=original[28+n:];out=bytearray(buf)
    require(len(doc["buffers"])==1 and "VRM" in doc.get("extensions",{}),"Expected self-contained VRM0")
    faces=[i for i,m in enumerate(doc["materials"]) if m.get("name","").endswith("_Face_00_SKIN")]
    require(len(faces)==1,"Expected one face material");face_id=faces[0]
    meshes=[m for m in doc["meshes"] if any(p.get("material")==face_id for p in m["primitives"])]
    require(len(meshes)==1,"Ambiguous face mesh");prims=meshes[0]["primitives"]
    pos_ids={p["attributes"]["POSITION"] for p in prims}
    normal_ids={p["attributes"]["NORMAL"] for p in prims if "NORMAL" in p["attributes"]}
    require(len(pos_ids)==len(normal_ids)==1,"Expected common face accessors")
    def read(i,dt,cols):
        a=doc["accessors"][i];v=doc["bufferViews"][a["bufferView"]]
        require("sparse" not in a and v["buffer"]==0,"Unsupported sparse/external accessor")
        size=np.dtype(dt).itemsize*cols;stride=v.get("byteStride",size)
        start=v.get("byteOffset",0)+a.get("byteOffset",0)
        require(stride>=size and start+max(0,a["count"]-1)*stride+size<=len(buf),"Accessor beyond input")
        return np.ndarray((a["count"],cols),dtype=dt,buffer=buf,offset=start,strides=(stride,np.dtype(dt).itemsize)).copy()
    pi,ni=next(iter(pos_ids)),next(iter(normal_ids))
    require(all(doc["accessors"][x]["componentType"]==5126 and doc["accessors"][x]["type"]=="VEC3" for x in (pi,ni)),"Position/normal must be float VEC3")
    pos=read(pi,"<f4",3);norm=read(ni,"<f4",3);require(pos.shape==norm.shape and np.isfinite(pos).all() and np.isfinite(norm).all(),"Invalid face vectors")
    require(np.max(np.abs(np.linalg.norm(norm,axis=1)-1))<.001,"Source normals must be normalized")
    face=set();protected=set()
    for p in prims:
        i=p["indices"];fmt={5125:"<u4",5123:"<u2",5121:"u1"}[doc["accessors"][i]["componentType"]]
        (face if p["material"]==face_id else protected).update(read(i,fmt,1).ravel().tolist())
    require(all(0<=i<len(pos) for i in face|protected),"Invalid face vertex index")
    key=lambda v:tuple(round(float(x),6) for x in v)
    excluded={key(pos[i]) for i in protected}
    lo=pos.min(axis=0);hi=pos.max(axis=0);extent=hi-lo
    require(np.all(extent>0) and np.all((extent/[.21746,.23319,.14848]>.65)&(extent/[.21746,.23319,.14848]<1.5)),"Unsupported head size")
    q=(pos-lo)/extent
    x=(q[:,0]-.5)*2;y=q[:,1];z=q[:,2]
    eligible=np.array([i in face and key(p) not in excluded for i,p in enumerate(pos)])
    # Avoid the silhouette, nose/mouth seams, upper hairline and ears.
    # Front skin fades toward a smoother horizontal anime envelope.
    # Keep all points on the back of the head untouched.
    weight=band(.12,.25,.70,.80,y)*band(-.82,-.58,.58,.82,x)*(1-smooth(.35,.62,z))*eligible*strength
    aim=np.stack([x*.72,(y-.47)*.45,-np.sqrt(np.maximum(.14,1-(x*.78)**2))],axis=1)
    aim/=np.linalg.norm(aim,axis=1,keepdims=True)
    active=weight>1e-6
    require(int(active.sum())>=40,"Insufficient protected cheek interior")
    final=norm.copy()
    mixed=norm[active]*(1-weight[active,None])+aim[active]*weight[active,None]
    mixed/=np.linalg.norm(mixed,axis=1,keepdims=True)
    final[active]=mixed.astype("<f4");require(np.array_equal(final[~active],norm[~active]),"Protected normal changed")
    angles=np.degrees(np.arccos(np.clip(np.sum(norm[active]*final[active],axis=1),-1,1)))
    require(np.max(angles)<=60 and np.max(angles)>=2,"Unbounded or imperceptible normal transfer")
    out.extend(b"\0"*(-len(out)%4));offset=len(out);out.extend(final.astype("<f4").tobytes())
    vi=len(doc["bufferViews"]);doc["bufferViews"].append(dict(buffer=0,byteOffset=offset,byteLength=len(out)-offset,target=34962))
    ai=len(doc["accessors"]);doc["accessors"].append(dict(bufferView=vi,componentType=5126,count=len(final),type="VEC3"))
    for p in prims:
        if p["material"]==face_id:p["attributes"]["NORMAL"]=ai
    require(buf==out[:len(buf)],"Original binary bytes changed")
    doc["buffers"][0]["byteLength"]=len(out)
    j=json.dumps(doc,separators=(",",":"),ensure_ascii=False).encode();j+=b" "*(-len(j)%4)
    result=struct.pack("<4sIII4s",b"glTF",2,28+len(j)+len(out),len(j),b"JSON")+j+struct.pack("<I4s",len(out),b"BIN\0")+out
    output.mkdir()
    (output/"normal-transfer.vrm").write_bytes(result)
    receipt=dict(source_sha256=expected,derived_sha256=sha(result),material=doc["materials"][face_id]["name"],strength=strength,
        normal_vertices=int(active.sum()),protected_nonface_indices=len(protected),source_bin_bytes_unchanged=len(buf),median_angle_degrees=float(np.median(angles)),max_angle_degrees=float(np.max(angles)),artistic_acceptance=False)
    (output/"normal-transfer-receipt.json").write_text(json.dumps(receipt,indent=2)+"\n")
    print(json.dumps(receipt))
if __name__=="__main__":
    a=argparse.ArgumentParser(description=__doc__);a.add_argument("source",type=Path);a.add_argument("output",type=Path);a.add_argument("--source-sha256",required=True);a.add_argument("--strength",type=float,required=True);p=a.parse_args();author(p.source,p.output,p.source_sha256,p.strength)
