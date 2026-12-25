#!/usr/bin/env python3
"""Opt-in relaxed anime running hands on measured VRM0 humanoid finger chains.

Adds only local finger rotations to Move and authored Sprint (if present). Existing animation tracks,
timing, contact curves and source files remain unchanged. The supported rest
rig has T-pose down-facing palms and identity local finger rotations; reject
other bases rather than guessing handedness. Artistic review is mandatory.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct

import numpy as np

PALETTES={
    "soft": {"Index":(20,30,12),"Middle":(24,35,14),"Ring":(27,38,17),"Little":(30,40,19),"Thumb":(10,15,8)},
    "medium":{"Index":(34,48,20),"Middle":(38,52,23),"Ring":(42,55,25),"Little":(44,57,28),"Thumb":(16,20,12)},
    "natural":{"Index":(20,30,12),"Middle":(24,35,14),"Ring":(27,38,17),"Little":(30,40,19),"Thumb":(12,17,8)},
}
PARTS=("Proximal","Intermediate","Distal")

def sha(data): return hashlib.sha256(data).hexdigest()
def encode(data): return (json.dumps(data,ensure_ascii=False,indent=2)+"\n").encode()
def require(ok,message):
    if not ok: raise ValueError(message)
def unit(v):
    v=np.array(v,dtype=float);n=np.linalg.norm(v)
    require(np.isfinite(v).all() and n>1e-6,"Invalid rest bone direction")
    return v/n

def rotate(v,axis,rad):
    return v*math.cos(rad)+np.cross(axis,v)*math.sin(rad)+axis*np.dot(axis,v)*(1-math.cos(rad))
def quaternion(axis,rad):
    return np.array([*(axis*math.sin(rad/2)).tolist(),math.cos(rad/2)])
def product(a,b):
    return np.array([*(a[3]*b[:3]+b[3]*a[:3]+np.cross(a[:3],b[:3])).tolist(),
                     a[3]*b[3]-np.dot(a[:3],b[:3])])
def author(project,style):
    root=project.parent
    source=project.read_bytes(); p=json.loads(source)
    char=p["character"]
    mp=root/char["asset_manifest"]; manifest=json.loads(mp.read_bytes())
    model=mp.parent/manifest["runtime"]["entry"]; raw=model.read_bytes()
    require(sha(raw)==manifest["runtime"]["sha256"],"Unverified character asset")
    tag,v,n,j,kind=struct.unpack_from("<4sIII4s",raw)
    require((tag,v,n,kind)==(b"glTF",2,len(raw),b"JSON"),"Expected native VRM/GLB")
    doc=json.loads(raw[20:20+j]); nodes=doc["nodes"]
    humanoid={b["bone"]:b["node"] for b in doc["extensions"]["VRM"]["humanoid"]["humanBones"]}
    names=[x.get("name","") for x in nodes]
    finger_tracks=[]; affected=set()
    for side,sign in (("left",-1),("right",1)):
        hand=humanoid[side+"Hand"]; palm=nodes[hand]
        require(np.allclose(palm.get("rotation",[0,0,0,1]),[0,0,0,1]),"Unsupported wrist bind basis")
        i=unit(nodes[humanoid[side+"IndexProximal"]]["translation"])
        m=unit(nodes[humanoid[side+"MiddleProximal"]]["translation"])
        l=unit(nodes[humanoid[side+"LittleProximal"]]["translation"])
        require(sign*m[0]>.85 and i[2]<m[2]<l[2] and abs(m[1])<.25,"Unsupported T-pose palm geometry")
        # Fingers extend along +/- X; thumb/index toward -Z and little toward
        # +Z. Infer the palm plane from actual spread, choose down-facing normal.
        normal=unit(np.cross(m,l-i));normal*=(-1 if normal[1]>0 else 1)
        require(normal[1]<-.85,"Unsupported palm direction")
        for digit,angles in PALETTES[style].items():
            chain=[humanoid[side+digit+part] for part in PARTS]
            require(chain[0] in palm["children"] and chain[1] in nodes[chain[0]]["children"] and
                    chain[2] in nodes[chain[1]]["children"],"Unexpected finger hierarchy")
            end=nodes[chain[2]].get("children",[])
            require(len(end)==1,"Expected one fingertip end")
            affected.update(chain+end)
            for joint,(ni,child,angle) in enumerate(zip(chain,chain[1:]+end,angles)):
                node=nodes[ni]
                require(np.allclose(node.get("rotation",[0,0,0,1]),[0,0,0,1]) and
                        np.allclose(node.get("scale",[1,1,1]),[1,1,1]),"Unsupported local bind transform")
                direction=unit(nodes[child]["translation"])
                opposition=np.array([0.,0.,0.,1.])
                opposed=direction
                # A relaxed bent thumb with no adduction can look like a
                # thumbs-up in side views. Bring the thumb base across the
                # palm toward the measured finger direction before curling.
                if style=="natural" and digit=="Thumb" and joint<2:
                    towards=unit(m-direction*np.dot(m,direction))
                    opposite_axis=unit(np.cross(direction,towards))
                    opposite_angle=math.radians((24,8)[joint])
                    opposition=quaternion(opposite_axis,opposite_angle)
                    opposed=rotate(direction,opposite_axis,opposite_angle)
                    require(np.dot(opposed,m)>np.dot(direction,m),"Thumb opposition wrong")
                axis=unit(np.cross(opposed,normal))
                rad=math.radians(angle)
                q=product(quaternion(axis,rad),opposition)
                require(abs(np.linalg.norm(q)-1)<1e-6,"Non-unit finger rotation")
                # The final rotation must bend toward the inferred palm.
                turned=rotate(opposed,axis,rad)
                require(np.dot(turned,normal)>np.dot(direction,normal)+.05,"Wrong bend direction")
                name=names[ni];require(name and names.count(name)==1,"Ambiguous native finger joint")
                finger_tracks.append((name,q.tolist()))
    require(len(finger_tracks)==30 and len(affected)==40,"Incomplete bilateral finger map")
    output=root/f"run-hands-{style}.project.json"
    receipts=[];writes=[]
    bindings=[("move",char["locomotion"]["move"])]
    if "motion" in char.get("sprint",{}):bindings.append(("sprint",char["sprint"]["motion"]))
    for label,binding in bindings:
        motion_path=root/binding["path"]; original=motion_path.read_bytes()
        require(sha(original)==binding["sha256"],"Unverified original motion")
        motion=json.loads(original);duration=motion["duration_seconds"]; existing=list(motion["tracks"])
        require(0<duration<=120 and not set(t["node"] for t in existing)&set(n for n,_ in finger_tracks),
                "Refusing to override authored fingers")
        motion["tracks"]+= [{"node":n,"rotation_xyzw":[[0,*q],[duration,*q]]} for n,q in finger_tracks]
        require(motion["tracks"][:len(existing)]==existing,"Existing motion changed")
        prepared=encode(motion);filename=f"run-hands-{style}-{label}.motion.json"
        binding.update(path=filename,sha256=sha(prepared));writes.append((root/filename,prepared))
        receipts.append(dict(label=label,same_original_tracks=len(existing),added_finger_tracks=30,duration_seconds=duration,
                             original_sha256=sha(original),candidate_sha256=sha(prepared)))
    report=dict(style=style,source_model_sha256=sha(raw),source_project_sha256=sha(source),
                affected_joint_indices=sorted(affected),motions=receipts,artistic_acceptance=False)
    writes.extend([(output,encode(p)),(root/f"run-hands-{style}.receipt.json",encode(report))])
    require(not any(path.exists() for path,_ in writes),"Refusing to overwrite existing candidate")
    for path,data in writes:
        with path.open("xb") as f:f.write(data)
    require(project.read_bytes()==source and model.read_bytes()==raw,"Source modified")
    print(json.dumps(report,indent=2))

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project",type=Path);parser.add_argument("--style",choices=PALETTES,required=True)
    args=parser.parse_args();author(args.project,args.style)
