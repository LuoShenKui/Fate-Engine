#!/usr/bin/env python3
"""Author a secondary-motion candidate for the pinned CC0 Shino review asset.

Only the original VRM0 spring stiffness and drag of explicitly selected hair
and skirt groups change. Geometry, skinning, source BIN, expressions,
collision sphere layout, gravity and all unrelated JSON are invariant.
"""
import argparse,copy,hashlib,json,math,struct,shutil
from pathlib import Path
PIN="aabae3de5e27e5d76d2cfca4a2e4a8b8bec5064b2bf0b301c049d3e741066b04"
def digest(data):return hashlib.sha256(data).hexdigest()
def write(path,d):path.write_text(json.dumps(d,indent=2,ensure_ascii=False)+"\n")
def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path);p.add_argument("output",type=Path)
    p.add_argument("--hair",nargs=2,type=float,required=True,metavar=("STIFFNESS","DRAG"))
    p.add_argument("--skirt",nargs=2,type=float,required=True,metavar=("STIFFNESS","DRAG"))
    a=p.parse_args();source=a.source.resolve();out=a.output.resolve()
    if out.exists() or out.is_relative_to(source):p.error("New separate directory required")
    for st,dr in (a.hair,a.skirt):
        if not (math.isfinite(st) and math.isfinite(dr) and 0<st<=100 and 0<=dr<=1):p.error("Spring settings outside engine bounds")
    profile=json.loads((source/"motion-combined.project.json").read_bytes())
    marker=Path(profile["character"]["asset_manifest"]);manifest=json.loads((source/marker).read_bytes())
    rel=marker.parent/manifest["runtime"]["entry"];old=(source/rel).read_bytes()
    if digest(old)!=PIN or manifest["runtime"]["sha256"]!=PIN or manifest["license"]["id"]!="CC0-1.0":p.error("Expected exact CC0 source")
    magic,version,length,js,kind=struct.unpack_from("<4sIII4s",old)
    if (magic,version,length,kind)!=(b"glTF",2,len(old),b"JSON"):p.error("Bad GLB")
    size,kind=struct.unpack_from("<I4s",old,20+js)
    if kind!=b"BIN\0" or 28+js+size!=len(old):p.error("Bad embedded buffer")
    d=json.loads(old[20:20+js]);original=copy.deepcopy(d)
    groups=d["extensions"]["VRM"]["secondaryAnimation"]["boneGroups"]
    selected=set(profile["character"]["secondary_spring_roots"])
    observed=set();changes=[]
    for i,g in enumerate(groups):
        names=[d["nodes"][n]["name"] for n in g["bones"]]
        if not set(names)&selected:continue
        if not set(names)<=selected:p.error("Partially selected spring group")
        is_hair=all(n.startswith("HairJoint-") for n in names)
        is_skirt=all("Skirt" in n for n in names)
        if not (is_hair or is_skirt):p.error("Non-hair/skirt group")
        st,dr=a.hair if is_hair else a.skirt
        changes.append(dict(group=i,roots=names,old=[g["stiffiness"],g["dragForce"]],new=[st,dr]))
        observed.update(names);g["stiffiness"]=st;g["dragForce"]=dr
    if observed!=selected or len(observed)!=21:p.error("Expected all 21 author roots")
    test=copy.deepcopy(d)
    for c in changes:
        g=test["extensions"]["VRM"]["secondaryAnimation"]["boneGroups"][c["group"]]
        g["stiffiness"],g["dragForce"]=c["old"]
    if test!=original:p.error("Unrelated metadata modified")
    encoded=json.dumps(d,separators=(",",":"),ensure_ascii=False,allow_nan=False).encode()
    encoded+=b" "*(-len(encoded)%4)
    new=struct.pack("<4sIII4s",b"glTF",2,28+len(encoded)+size,len(encoded),b"JSON")+encoded+old[20+js:]
    shutil.copytree(source,out)
    (out/rel).write_bytes(new)
    manifest["runtime"]["sha256"]=digest(new)
    # Preserve the original asset identity and CC0 permission; record the
    # derivative using the independent authoring receipt.
    write(out/marker,manifest)
    write(out/"secondary-style-receipt.json",dict(source_sha256=PIN,candidate_sha256=digest(new),
         binary_sha256=digest(old[28+js:]),binary_unchanged=True,changes=changes,visual_acceptance=False))
    print(digest(new))
if __name__=="__main__":main()
