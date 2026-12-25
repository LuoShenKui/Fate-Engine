#!/usr/bin/env python3
"""Append explicit dense artist-vertex shadow data to a GLB without altering source geometry.
Input JSON: {"slot name": {"POSITION accessor index": [signed bias per vertex]}}.
Existing author data is protected; no implicit paint or overwriting is performed.
Shared original attribute streams stay shared, including the simulated garment
and collision-body primitives. Only indexed vertices of painted slots contribute.
"""
import argparse,hashlib,json,math,struct
from pathlib import Path

ATTR="_FATE_SHADOW_BIAS"

def derive(data, paint):
    if not isinstance(paint,dict) or not paint: raise ValueError("Explicit material paint map required")
    magic,version,total,jlen,jkind=struct.unpack_from("<4sIIII",data)
    if (magic,version,total,jkind)!=(b"glTF",2,len(data),0x4E4F534A): raise ValueError("GLB2 required")
    doc=json.loads(data[20:20+jlen])
    start=20+jlen
    blen,bkind=struct.unpack_from("<II",data,start)
    if bkind!=0x004E4942 or start+8+blen!=len(data) or len(doc["buffers"])!=1 or "uri" in doc["buffers"][0]:
        raise ValueError("One embedded GLB buffer required")
    declared=doc["buffers"][0]["byteLength"]
    if not 0<=blen-declared<=3: raise ValueError("Invalid embedded buffer size")
    source=data[start+8:start+8+declared]
    body=bytearray(source)
    slots=doc["materials"]
    used=set()
    groups={}
    for mesh in doc["meshes"]:
        for primitive in mesh["primitives"]:
            attrs=primitive["attributes"]
            if ATTR in attrs:
                raise ValueError("Existing artist shadow stream is protected")
            # These are the immutable geometry attributes used by the runtime
            # cache. Keep every physically shared stream as one accessor.
            key=tuple(attrs.get(a) for a in ("POSITION","NORMAL","TEXCOORD_0","JOINTS_0","WEIGHTS_0","COLOR_0"))
            groups.setdefault(key,[]).append(primitive)

    def indices(primitive, count):
        a=doc["accessors"][primitive["indices"]]
        if a["type"]!="SCALAR" or a.get("normalized",False) or "sparse" in a:
            raise ValueError("Dense unsigned indexed primitives required")
        fmt={5121:"B",5123:"H",5125:"I"}.get(a["componentType"])
        if not fmt: raise ValueError("Unsigned indices required")
        v=doc["bufferViews"][a["bufferView"]]
        size=struct.calcsize(fmt)
        off=v.get("byteOffset",0)+a.get("byteOffset",0)
        stride=v.get("byteStride",size)
        if stride<size or a["count"]<=0 or off<0 or off+(a["count"]-1)*stride+size>len(source):
            raise ValueError("Invalid index data")
        result=set(struct.unpack_from("<"+fmt,source,off+i*stride)[0] for i in range(a["count"]))
        if not result or max(result)>=count: raise ValueError("Index out of bounds")
        return result

    for group in groups.values():
        pos=group[0]["attributes"]["POSITION"]
        count=doc["accessors"][pos]["count"]
        values=[0.0]*count
        assigned=set()
        for primitive in group:
            if "material" not in primitive: continue
            slot=slots[primitive["material"]]["name"]
            if slot not in paint: continue
            if sum(m.get("name")==slot for m in slots)!=1: raise ValueError("Ambiguous material")
            key=(slot,str(pos))
            if not isinstance(paint[slot],dict) or str(pos) not in paint[slot]: raise ValueError("Missing primitive paint")
            selected=paint[slot][str(pos)]
            if not isinstance(selected,list) or len(selected)!=count: raise ValueError("Paint length must match POSITION")
            if not all(type(v) in (int,float) and math.isfinite(v) and -1<=v<=1 for v in selected):
                raise ValueError("Bias must be finite and in [-1,1]")
            used.add(key)
            for i in indices(primitive,count):
                if i in assigned and values[i]!=selected[i]:
                    raise ValueError("Conflicting paint on shared geometry vertex")
                values[i]=selected[i]
                assigned.add(i)
        if not assigned: continue
        encoded=struct.pack("<"+"f"*len(values),*values)
        body.extend(bytes((-len(body))%4))
        view=len(doc["bufferViews"])
        doc["bufferViews"].append({"buffer":0,"byteOffset":len(body),"byteLength":len(encoded),"target":34962})
        body.extend(encoded)
        a=len(doc["accessors"])
        doc["accessors"].append({"bufferView":view,"componentType":5126,"count":len(values),"type":"SCALAR",
            "min":[min(values)],"max":[max(values)]})
        for primitive in group:
            primitive["attributes"][ATTR]=a
    expected={(slot,a) for slot,entries in paint.items() for a in entries}
    if not used or used!=expected: raise ValueError("Unmatched material/stream paint")
    assert body[:len(source)]==source
    doc["buffers"][0]["byteLength"]=len(body)
    body.extend(bytes((-len(body))%4))
    js=json.dumps(doc,ensure_ascii=False,separators=(",",":")).encode()
    js+=b" "*((-len(js))%4)
    final=struct.pack("<4sIIII",b"glTF",2,28+len(js)+len(body),len(js),0x4E4F534A)+js+struct.pack("<II",len(body),0x004E4942)+body
    return final

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path)
    parser.add_argument("paint",type=Path)
    parser.add_argument("output",type=Path)
    args=parser.parse_args()
    src=args.source.read_bytes()
    dst=derive(src,json.loads(args.paint.read_text()))
    with args.output.open("xb") as f:f.write(dst)
    print(json.dumps({"source_sha256":hashlib.sha256(src).hexdigest(),"derived_sha256":hashlib.sha256(dst).hexdigest()}))

if __name__=="__main__": main()
