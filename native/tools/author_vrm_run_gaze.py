#!/usr/bin/env python3
"""Art-directed upward run gaze without modifying root, limbs or timing.

This is an opt-in native motion asset authoring step for the verified VRM0
T-pose basis (head local -Z forward, +Y up). The renderer still evaluates the
real authored skeleton, view correction, skinning and springs.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct

import numpy as np


def sha(b): return hashlib.sha256(b).hexdigest()
def encode(x): return (json.dumps(x,ensure_ascii=False,indent=2)+"\n").encode()
def require(ok,why):
    if not ok: raise ValueError(why)
def multiply(a,b):
    return np.array([*(a[3]*b[:3]+b[3]*a[:3]+np.cross(a[:3],b[:3])),a[3]*b[3]-np.dot(a[:3],b[:3])])


def author(project,degrees):
    require(math.isfinite(degrees) and 0<degrees<=20,"Unbounded upward gaze offset")
    root=project.parent; source=project.read_bytes(); p=json.loads(source); char=p["character"]
    manifest_path=root/char["asset_manifest"]; manifest=json.loads(manifest_path.read_bytes())
    model=manifest_path.parent/manifest["runtime"]["entry"]; asset=model.read_bytes()
    require(sha(asset)==manifest["runtime"]["sha256"],"Unverified native model")
    tag,v,n,j,kind=struct.unpack_from("<4sIII4s",asset)
    require((tag,v,n,kind)==(b"glTF",2,len(asset),b"JSON"),"Expected VRM/GLB")
    doc=json.loads(asset[20:20+j]); nodes=doc["nodes"]
    humanoid={b["bone"]:b["node"] for b in doc["extensions"]["VRM"]["humanoid"]["humanBones"]}
    head=humanoid["head"]; neck=humanoid["neck"]; rest=nodes[head]
    require(head in nodes[neck]["children"] and np.allclose(rest.get("rotation",[0,0,0,1]),[0,0,0,1]) and
            np.allclose(rest.get("scale",[1,1,1]),[1,1,1]) and rest["translation"][1]>.04,
            "Unsupported head bind basis")
    # Verify authored eyes in front of the skull on local -Z.
    parents={child:i for i,node in enumerate(nodes) for child in node.get("children",[])}
    def head_relative(ni):
        position=np.zeros(3)
        while ni!=head:
            require(ni in parents,"Eye outside head hierarchy")
            item=nodes[ni]
            require(np.allclose(item.get("rotation",[0,0,0,1]),[0,0,0,1]) and
                    np.allclose(item.get("scale",[1,1,1]),[1,1,1]),"Unsupported eye bind basis")
            position+=np.array(item["translation"])
            ni=parents[ni]
        return position
    eyes=[head_relative(humanoid[side+"Eye"]) for side in ("left","right")]
    require(all(t[2]<-.01 for t in eyes) and eyes[0][0]<0<eyes[1][0],"Unsupported head facing basis")
    descendants=set()
    def visit(ni):
        require(ni not in descendants,"Invalid head hierarchy")
        descendants.add(ni)
        for child in nodes[ni].get("children",[]):visit(child)
    visit(head)
    name=rest["name"]; require(sum(item.get("name")==name for item in nodes)==1,"Ambiguous head node")
    angle=math.radians(degrees); delta=np.array([math.sin(angle/2),0,0,math.cos(angle/2)])
    bindings=[("move",char["locomotion"]["move"])]
    if "motion" in char.get("sprint",{}):bindings.append(("sprint",char["sprint"]["motion"]))
    out=[];results=[]
    stem=f"run-gaze-{degrees:g}"
    for label,binding in bindings:
        src=root/binding["path"]; original=src.read_bytes()
        require(sha(original)==binding["sha256"],"Unverified source motion")
        clip=json.loads(original); tracks=clip["tracks"]
        matched=[t for t in tracks if t["node"]==name]; require(len(matched)==1,"Expected authored head track")
        snapshots=[t for t in tracks if t["node"]!=name]; keys=matched[0]["rotation_xyzw"]
        old=[key[:] for key in keys]
        for key in keys:
            q=np.array(key[1:],dtype=float); require(np.isfinite(q).all() and abs(np.linalg.norm(q)-1)<.002,"Invalid authored head quaternion")
            q=q/np.linalg.norm(q); updated=multiply(q,delta);updated/=np.linalg.norm(updated)
            key[1:]=updated.tolist()
        require([k[0] for k in keys]==[k[0] for k in old] and
                [t for t in tracks if t["node"]!=name]==snapshots,"Unrelated motion changed")
        raw=encode(clip); fn=f"{stem}-{label}.motion.json"
        binding.update(path=fn,sha256=sha(raw)); out.append((root/fn,raw))
        results.append(dict(label=label,original_sha256=sha(original),candidate_sha256=sha(raw),
                            duration=clip["duration_seconds"],same_other_tracks=len(snapshots),head_keys=len(keys)))
    receipt=dict(source_asset_sha256=sha(asset),source_project_sha256=sha(source),pitch_up_degrees=degrees,
                 head_node=head,head_subtree=sorted(descendants),motions=results,artistic_acceptance=False)
    out.extend([(root/f"{stem}.project.json",encode(p)),(root/f"{stem}.receipt.json",encode(receipt))])
    require(not any(path.exists() for path,_ in out),"Refusing to overwrite candidate")
    for path,raw in out:
        with path.open("xb") as f:f.write(raw)
    require(project.read_bytes()==source and model.read_bytes()==asset,"Source changed during authoring")
    print(json.dumps(receipt,indent=2))

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project",type=Path);parser.add_argument("--degrees",type=float,required=True)
    args=parser.parse_args();author(args.project,args.degrees)
