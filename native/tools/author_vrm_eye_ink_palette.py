#!/usr/bin/env python3
"""Opt-in anime eye-line ink palette authored in original VRM material values.

Only two explicitly named facial line materials are altered. Original embedded
textures (including alpha), BIN, meshes, skin, morph targets, and motion
remain intact. Never overwrite the original signed asset.
"""
import argparse
import hashlib
import json
from pathlib import Path
import struct

PALETTES={
    "muted":(.060,.030,.036),
    "ink":(.028,.024,.040),
}
TARGETS=("F00_000_00_FaceEyeline_00_FACE","F00_000_00_FaceEyelash_00_FACE")

def sha(b):return hashlib.sha256(b).hexdigest()
def encoded(x):return (json.dumps(x,ensure_ascii=False,indent=2)+"\n").encode()
def require(ok,msg):
    if not ok:raise ValueError(msg)
def srgb(x):return 12.92*x if x<=.0031308 else 1.055*x**(1/2.4)-.055

def author(project,style):
    root=project.parent
    source=project.read_bytes();p=json.loads(source);char=p["character"]
    manifest_path=root/char["asset_manifest"];manifest_original=manifest_path.read_bytes();m=json.loads(manifest_original)
    asset=manifest_path.parent/m["runtime"]["entry"];raw=asset.read_bytes();require(sha(raw)==m["runtime"]["sha256"],"Unverified signed input")
    tag,v,n,j,kind=struct.unpack_from("<4sIII4s",raw);require((tag,v,n,kind)==(b"glTF",2,len(raw),b"JSON"),"Expected VRM/GLB")
    doc=json.loads(raw[20:20+j]);size,tag=struct.unpack_from("<I4s",raw,20+j);binary=raw[28+j:];require(tag==b"BIN\0" and size==len(binary),"Expected unchanged single BIN")
    properties=doc["extensions"]["VRM"]["materialProperties"];require(len(properties)==len(doc["materials"]),"VRM material mapping mismatch")
    changed=[];rgb=list(PALETTES[style])
    for name in TARGETS:
        indices=[i for i,x in enumerate(doc["materials"]) if x.get("name")==name]
        require(len(indices)==1,"Missing or ambiguous eye-line material "+name)
        i=indices[0];entry=doc["materials"][i];prop=properties[i]
        require(prop.get("name")==name and entry.get("alphaMode")=="BLEND","Unexpected authored face layer")
        pbr=entry["pbrMetallicRoughness"];old=list(pbr["baseColorFactor"]);require(len(old)==4 and old[-1]==1,"Unsupported alpha")
        require(old[0]>old[1]*3 and old[0]>old[2]*3,"Expected original warm red ink; refusing layered modification")
        pbr["baseColorFactor"]=[*rgb,old[3]]
        vectors=prop["vectorProperties"]
        require(len(vectors["_Color"])==len(vectors["_ShadeColor"])==4,"Unexpected VRM color fields")
        before={k:vectors[k][:] for k in ["_Color","_ShadeColor"]}
        # Document equivalent VRM0 sRGB author color and darker shade hue. The
        # native renderer consumes glTF linear factor. Preserve each alpha.
        vectors["_Color"]=[*[srgb(x) for x in rgb],before["_Color"][3]]
        vectors["_ShadeColor"]=[*[srgb(x*.72) for x in rgb],before["_ShadeColor"][3]]
        changed.append(dict(material=name,old_linear=old,new_linear=pbr["baseColorFactor"],old_vrm=before,new_vrm={k:vectors[k] for k in before}))
    outjson=json.dumps(doc,separators=(",",":"),ensure_ascii=False).encode();outjson+=b" "*(-len(outjson)%4)
    result=struct.pack("<4sIII4s",b"glTF",2,28+len(outjson)+len(binary),len(outjson),b"JSON")+outjson+struct.pack("<I4s",len(binary),b"BIN\0")+binary
    # Verify all other JSON fields and arrays, and every original binary byte.
    restored=json.loads(outjson)
    for item in changed:
        i=next(i for i,x in enumerate(restored["materials"]) if x["name"]==item["material"])
        restored["materials"][i]["pbrMetallicRoughness"]["baseColorFactor"]=item["old_linear"]
        for key,val in item["old_vrm"].items():restored["extensions"]["VRM"]["materialProperties"][i]["vectorProperties"][key]=val
    require(restored==json.loads(raw[20:20+j]) and result.endswith(binary),"Unexpected non-ink modification")
    target=asset.parent/f"shino-eye-ink-{style}.vrm"; manifest_target=asset.parent/f"eye-ink-{style}.asset.json"; project_target=root/f"eye-ink-{style}.project.json"
    m["runtime"].update(entry=target.name,sha256=sha(result))
    m["provenance"]["author"]+="; Fate Engine (eye-line ink review)"
    m["provenance"]["source"]+="; native/tools/author_vrm_eye_ink_palette.py"
    p["character"]["asset_manifest"]=manifest_target.relative_to(root).as_posix()
    receipt=dict(original_sha256=sha(raw),derived_sha256=sha(result),style=style,changed_materials=changed,all_nonmaterial_json_unchanged=True,original_binary_bytes_unchanged=len(binary),artistic_acceptance=False)
    writes=[(target,result),(manifest_target,encoded(m)),(project_target,encoded(p)),(root/f"eye-ink-{style}.receipt.json",encoded(receipt))]
    require(not any(path.exists() for path,_ in writes),"Refusing to overwrite an existing candidate")
    for path,value in writes:
        with path.open("xb") as f:f.write(value)
    require(asset.read_bytes()==raw and project.read_bytes()==source and manifest_path.read_bytes()==manifest_original,"Source changed")
    print(json.dumps(receipt,indent=2))
if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("project",type=Path);p.add_argument("--style",choices=PALETTES,required=True)
    args=p.parse_args();author(args.project,args.style)
