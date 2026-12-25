#!/usr/bin/env python3
"""Redistribute exaggerated running swing-leg flexion without editing support keys.

Opt-in native motion asset authoring on a verified VRM 0.x rig. Protect the
authored contact windows and neighbouring interpolation keys; keep root,
clip duration, other tracks, all original assets and physical speed intact.
The brief sprint/high-action clip is intentionally untouched. The output
still requires actual native contact/garment/visual review.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import numpy as np


def digest(data): return hashlib.sha256(data).hexdigest()
def encode(data): return (json.dumps(data, ensure_ascii=False, indent=2)+"\n").encode()
def require(condition, message):
    if not condition:
        raise ValueError(message)


def mul(a,b):
    return np.array([*(a[3]*b[:3]+b[3]*a[:3]+np.cross(a[:3],b[:3])),
                     a[3]*b[3]-np.dot(a[:3],b[:3])])


def rotate(q,v):
    return v+2*np.cross(q[:3],np.cross(q[:3],v)+q[3]*v)


def angle(q,segment):
    v=rotate(q,segment)
    return math.degrees(math.atan2(-v[2],-v[1]))


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("project",type=Path)
    ap.add_argument("--move-cap",type=float,choices=(58.,62.,66.),default=62.)
    ap.add_argument("--preserve-other-stance",action="store_true")
    args=ap.parse_args()
    source=args.project;root=source.parent;original=source.read_bytes();project=json.loads(original)
    char=project["character"];loc=char["locomotion"]
    manifest=root/char["asset_manifest"];m=json.loads(manifest.read_bytes())
    asset=manifest.parent/m["runtime"]["entry"];blob=asset.read_bytes()
    require(digest(blob)==m["runtime"]["sha256"],"Motion rig hash mismatch")
    tag,version,length,n,kind=struct.unpack_from("<4sIII4s",blob)
    require((tag,version,length,kind)==(b"glTF",2,len(blob),b"JSON"),"Expected verified VRM0")
    rig=json.loads(blob[20:20+n]);nodes=rig["nodes"];human={x["bone"]:x["node"] for x in rig["extensions"]["VRM"]["humanoid"]["humanBones"]}
    hips=human["hips"];sides={}
    for side in ("left","right"):
        hi,lo=human[side+"UpperLeg"],human[side+"LowerLeg"]
        require(hi in nodes[hips]["children"] and lo in nodes[hi]["children"],"Unsupported upper-leg hierarchy")
        for node in (hi,lo):
            require(np.allclose(nodes[node].get("rotation",[0,0,0,1]),[0,0,0,1]) and np.allclose(nodes[node].get("scale",[1,1,1]),[1,1,1]),"Unsupported leg bind basis")
        segment=np.asarray(nodes[lo]["translation"],dtype=float)
        require(segment[1]<-.2 and abs(segment[2])<.03,"Unsupported thigh bind direction")
        window=loc["walk_support"][side]["phase"]
        require(len(window)==3 and 0<=window[0]<window[1]<=1,"Invalid support window")
        sides[side]=(nodes[hi]["name"],segment,window)
    results=[];out=[];stem=f"run-thigh-{args.move_cap:g}"+("-stance-safe" if args.preserve_other_stance else "-move-only")
    for label,binding,cap in (("move",loc["move"],args.move_cap),):
        src=root/binding["path"];raw=src.read_bytes();require(digest(raw)==binding["sha256"],"Motion source hash mismatch")
        clip=json.loads(raw);duration=float(clip["duration_seconds"])
        original_clip=json.loads(raw)
        if not math.isfinite(duration) or duration<=0:raise ValueError("Invalid motion duration")
        metrics={}
        for side,(name,segment,window) in sides.items():
            tracks=[t for t in clip["tracks"] if t["node"]==name];require(len(tracks)==1,"Missing or duplicate thigh track")
            keys=tracks[0]["rotation_xyzw"];before=[k[:] for k in keys]
            # Leave all authored support and adjacent interpolation keys intact.
            # A 0.075 cycle guard exceeds one 24 Hz sample in this run clip.
            guard=.075+float(window[2])
            protected=lambda phase:any(window[0]-guard<=phase+shift<=window[1]+guard for shift in (-1.,0.,1.))
            changed=0;old_peak=-360.;new_peak=-360.
            changed_indices=[]
            for ki,key in enumerate(keys):
                t=float(key[0]);q=np.asarray(key[1:],float)
                require(np.isfinite(q).all() and abs(np.linalg.norm(q)-1)<.002,"Invalid authored quaternion")
                q/=np.linalg.norm(q);flex=angle(q,segment)
                old_peak=max(old_peak,flex)
                phase=t/duration
                # Smooth compression, not a hard clamp. Derivative joins the
                # original trajectory continuously at onset.
                onset=cap-12.
                interval_clear=True
                if args.preserve_other_stance:
                    # Each modified quaternion affects BOTH adjoining interpolation
                    # segments. At loop endpoints include the wrapped neighbour.
                    prev=float(keys[ki-1][0])/duration if ki else float(keys[-2][0])/duration-1.
                    nxt=float(keys[ki+1][0])/duration if ki+1<len(keys) else float(keys[1][0])/duration+1.
                    for _,_,w in sides.values():
                        for shift in (-1.,0.,1.):
                            if max(prev,w[0]-w[2]+shift)<=min(nxt,w[1]+w[2]+shift):
                                interval_clear=False
                if flex>onset and not protected(phase) and interval_clear:
                    target=onset+(cap-onset)*math.tanh((flex-onset)/(cap-onset))
                    correction=math.radians(target-flex)
                    q=mul(np.array([math.sin(correction/2),0,0,math.cos(correction/2)]),q)
                    q/=np.linalg.norm(q)
                    key[1:]=q.tolist();changed+=1;changed_indices.append(ki)
                new_peak=max(new_peak,angle(q,segment))
            require(all(a[0]==b[0] for a,b in zip(before,keys)) and all(a==b for a,b in zip(before,keys) if protected(a[0]/duration)),"Support key changed")
            metrics[side]=dict(changed_keys=changed, max_original_flex_deg=old_peak,max_candidate_flex_deg=new_peak,protected_phase_guard=guard,changed_indices=changed_indices)
        protected_names={x[0] for x in sides.values()}
        require([t for t in clip["tracks"] if t["node"] not in protected_names]==[t for t in original_clip["tracks"] if t["node"] not in protected_names],"Unrelated action track changed")
        require(clip["duration_seconds"]==original_clip["duration_seconds"],"Duration changed")
        payload=encode(clip);filename=f"{stem}-{label}.motion.json"
        binding.update(path=filename,sha256=digest(payload));out.append((root/filename,payload))
        results.append(dict(label=label,source=digest(raw),candidate=digest(payload),duration=duration,sides=metrics))
    receipt=dict(source_project_sha256=digest(original),asset_sha256=digest(blob),move_cap=args.move_cap,sprint_unchanged=True,both_stance_interpolation_protected=args.preserve_other_stance,clips=results,artistic_accepted=False)
    out.extend([(root/f"{stem}.project.json",encode(project)),(root/f"{stem}.receipt.json",encode(receipt))])
    require(not any(p.exists() for p,_ in out),"Refusing to overwrite a review candidate")
    for p,payload in out:
        with p.open("xb") as f:f.write(payload)
    require(source.read_bytes()==original and asset.read_bytes()==blob,"Source mutated")
    print(json.dumps(receipt,indent=2))


if __name__=="__main__":main()
