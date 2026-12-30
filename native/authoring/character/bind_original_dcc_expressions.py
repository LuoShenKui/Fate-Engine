"""Explicitly bind independently authored Blender shape keys to Fate v3.

The CLI writes a new GLB only after the structural preflight passes.
Original mesh/material/buffer payload and input files remain unchanged.
Actual native importer/Cook and art/physics acceptance are separate.
"""
import argparse
import json
import struct
from pathlib import Path
from preflight_original_dcc_glb import GLB,LIMIT,EXPRESSION_TARGETS,STATIC_PREFIXES,expect,report


def bind(raw,mapping):
    source=GLB(raw)
    d=source.doc
    expect(not any(d.get(k) for k in ("extensionsUsed","extensionsRequired","extensions")),
           "Begin with a plain glTF export, not an already bound/extended asset")
    expect(isinstance(mapping,dict) and set(mapping)=={"version","expressions"}
           and type(mapping["version"]) is int and mapping["version"]==1,
           "Mapping schema version 1 required")
    groups=mapping["expressions"]
    expect(isinstance(groups,dict) and groups and groups.keys()<=EXPRESSION_TARGETS.keys(),
           "Explicit blink and/or smile groups required")
    out={}
    owners=set()
    for id,group in groups.items():
        expect(isinstance(group,list) and 0<len(group)<=64,"Expression bind count outside budget")
        out[id]=[]
        semantic=EXPRESSION_TARGETS[id]
        for entry in group:
            expect(isinstance(entry,dict) and set(entry)=={"node","authored_target"} and
                   isinstance(entry["node"],str) and isinstance(entry["authored_target"],str),
                   "Each entry requires exact node and authored_target")
            name,target=entry["node"],entry["authored_target"]
            expect(not target.startswith(STATIC_PREFIXES),"Static identity cannot be renamed into an expression")
            expect(not target.startswith("FATE_EXP_") or target==semantic,"Cannot reassign reserved expression target")
            nodes=[n for n in d["nodes"] if n.get("name")==name]
            expect(len(nodes)==1 and all(k in nodes[0] for k in ("mesh","skin")),
                   f"{name}: requires exactly one rigged node")
            n=nodes[0]
            m=d["meshes"][n["mesh"]]
            expect(len(m["primitives"])==1 and sum(v.get("mesh")==n["mesh"] for v in d["nodes"])==1,
                   f"{name}: requires one primitive and one mesh owner")
            names=m["extras"]["targetNames"]
            expect(names.count(target)==1 and (semantic==target or semantic not in names),
                   f"{name}: ambiguous/missing shape key {target}")
            index=names.index(target)
            owner=(n["mesh"],index)
            expect(owner not in owners,"Duplicate or aliased expression bind")
            owners.add(owner)
            p=m["primitives"][0]
            expect(set(p["targets"][index])=={"POSITION"},f"{name}: export position-only morphs for v3")
            names[index]=semantic
            out[id].append({"node":name,"target":semantic})
    d["extensionsUsed"]=["FATE_npr_expression"]
    d["extensions"]={"FATE_npr_expression":{"version":3,"expressions":out}}
    j=json.dumps(d,separators=(",",":"),allow_nan=False).encode()
    j+=b" "*((-len(j))%4)
    b=bytes(source.buf)
    result=struct.pack("<4s4I", b"glTF",2,28+len(j)+len(b),len(j),0x4e4f534a)+j+struct.pack("<2I",len(b),0x004e4942)+b
    receipt=report(result)
    expect(receipt["checks_pass"],json.dumps(receipt["issues"],ensure_ascii=False))
    return result,receipt


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("source",type=Path)
    ap.add_argument("mapping",type=Path)
    ap.add_argument("output",type=Path)
    args=ap.parse_args()
    try:
        with args.source.open("rb") as f:raw=f.read(LIMIT+1)
        result,receipt=bind(raw,json.loads(args.mapping.read_text()))
        with args.output.open("xb") as f:f.write(result)
    except (OSError,ValueError,TypeError,IndexError,KeyError,struct.error) as e:
        ap.exit(1,f"Authored expression binding rejected: {e}\n")
    print(json.dumps(receipt,indent=2,ensure_ascii=False))

if __name__=="__main__":
    main()
