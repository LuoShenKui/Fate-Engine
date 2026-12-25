#!/usr/bin/env python3
"""Verify actual doorless scene root/exposure invariance and authored secondary motion.

Four profiles are required: base, spring, support and combined. The material,
motion clips and world are identical; only the specified motion opt-ins differ.
This is technical evidence, not artistic approval.
"""
import argparse
import hashlib
import json
import math
import statistics
import struct
from pathlib import Path
import numpy as np

NAMES=("base","spring","support","combined")
def require(condition, message):
    if not condition:
        raise ValueError(message)

def rows(path):
    log=path.read_text()
    require(log.rstrip().endswith("Fate Native Room GPU bootstrap exited cleanly."), f"Incomplete native replay: {path}")
    data={}
    for line in log.splitlines():
        fields=line.split(",")
        if fields[0] in ("StreetCamera","StreetExpression","Sole","Gait","Support","StreetSecondary","StreetSecondaryNode","StreetCameraMorphPixels","StreetIdleAir"):
            key=(int(fields[1]),int(fields[2])) if fields[0]=="StreetSecondaryNode" else int(fields[1])
            group=data.setdefault(fields[0],{})
            require(key not in group, f"Duplicate trace {fields[0]} {key}")
            group[key]=fields[3:] if fields[0]=="StreetSecondaryNode" else fields[2:]
    n=len(data["Sole"])
    require(n in (168,360), f"Unexpected frame count {n}")
    for label in ("Sole","StreetCamera","StreetExpression"):
        require(set(data[label])==set(range(n)),f"Missing {label} frames")
    return log,data

def summarize_feet(data, windows=((.24,.36),(.74,.87))):
    sole=data["Sole"]
    gait=data.get("Gait",{})
    out=[]
    for side,(lo,hi) in enumerate(windows):
        toe=10+6*side
        steps=[]
        all_steps=[]
        for i in range(1,len(sole)):
            a,b=(list(map(float,sole[j])) for j in (i-1,i))
            if min(a[1],b[1])!=1 or min(a[2],b[2])<.5:
                continue
            support=data.get("Support",{})
            if support:
                # A support solve samples continuous gait phase even between
                # authored exposures. Use its actual eligibility/activation,
                # not the stale held phase printed by the authored Gait trace.
                if not all(j in support for j in (i-1,i)):continue
                states=[list(map(float,support[j])) for j in (i-1,i)]
                if not all(lo<=v[0]<=hi and v[1]==1 and v[2+side]==1 for v in states):continue
            else:
                if not all(j in gait for j in (i-1,i)):continue
                states=[list(map(float,gait[j])) for j in (i-1,i)]
                if not all(lo<=v[0]<=hi and v[1]>=.95 and v[2]==1 for v in states):continue
            delta=1000*math.hypot(b[toe]-a[toe],b[toe+2]-a[toe+2])
            all_steps.append(delta)
            if b[0]==0:steps.append(delta)
        def stats(v):
            return dict(samples=len(v),median_mm=statistics.median(v) if v else None,
                        p95_mm=float(np.percentile(v,95)) if v else None,max_mm=max(v) if v else None)
        out.append({"side":("left","right")[side],"held":stats(steps),"all_core":stats(all_steps)})
    return out

def summarize_contact_height(data, windows):
    """Published sole points relative to the grounded physical capsule foot.
    For the flat street fixture the physical root is the verified floor.
    Use the displayed Ozz phase, not the continuous support solver phase.
    A run has an aerial pose, so only the authored core interval is eligible
    for the planted-height metric; still report penetration throughout.
    """
    require(len(windows)==2 and all(0<=lo<hi<=1 for lo,hi in windows),
            "Expected two non-wrapping contact windows")
    gait=data.get("Gait",{})
    samples=[[],[]]
    penetrations=[]
    for frame,row in data["Sole"].items():
        a=list(map(float,row))
        if frame not in gait or a[1]!=1 or a[2]<.5:continue
        phase,weight,moving=map(float,gait[frame])
        if weight<.95 or moving!=1:continue
        heights=[1000*(a[k]-a[5]) for k in (8,11,14,17)]
        penetrations.append(max(0,-min(heights)))
        for side,(lo,hi) in enumerate(windows):
            if lo<=phase<=hi:
                samples[side].append((frame, min(heights[2*side:2*side+2])))
    def stats(v):
        if not v:return dict(samples=0,median_mm=None,p95_mm=None,max_mm=None,min_mm=None)
        return dict(samples=len(v),median_mm=statistics.median(v),
                    p95_mm=float(np.percentile(v,95)),max_mm=max(v),min_mm=min(v))
    return dict(feet={side:dict(**stats([y for _,y in values]),
                     frames=[(frame,y) for frame,y in values])
                     for side,values in zip(("left","right"),samples)},
                max_penetration_mm=max(penetrations,default=None))


def mesh_rig(project):
    p=json.loads(project.read_bytes())
    desc=json.loads((project.parent/p["character"]["asset_manifest"]).read_bytes())
    asset=(project.parent/p["character"]["asset_manifest"]).parent/desc["runtime"]["entry"]
    raw=asset.read_bytes()
    require(hashlib.sha256(raw).hexdigest()==desc["runtime"]["sha256"],"Asset hash mismatch")
    n,typ=struct.unpack_from("<II",raw,12)
    require(typ==0x4e4f534a,"Expected GLB JSON")
    d=json.loads(raw[20:20+n]); nodes=d["nodes"]; rig=d["extensions"]["VRM"]["secondaryAnimation"]
    selected=set(p["character"]["secondary_spring_roots"])
    by_name={v.get("name"):i for i,v in enumerate(nodes)}
    require(len(selected)==len([v for v in selected if v in by_name]),"Missing spring root")
    roles={"hair":set(),"skirt":set()}; links=[]
    for group in rig["boneGroups"]:
        for root in group["bones"]:
            name=nodes[root].get("name")
            if name not in selected:continue
            role="hair" if name.startswith("HairJoint-") else "skirt" if "Skirt" in name else "other"
            roles.setdefault(role,set()).add(root)
            node=root
            while nodes[node].get("children"):
                child=nodes[node]["children"]
                require(len(child)==1,"Expected validated linear chain")
                tip=child[0];links.append((node,tip,group));roles[role].add(tip);node=tip
    require(len(links)>0 and all(roles.values()),"No observed chain nodes")
    return nodes,rig,roles,links

def matrix_metrics(data,nodes,rig,roles,links):
    n=len(data["Sole"]); m=len(nodes)
    trace=data["StreetSecondary"]; values=data["StreetSecondaryNode"]
    require(set(trace)==set(range(n)) and len(values)==n*m,"Missing secondary pose matrices")
    seq=np.array([[list(map(float,values[i,j])) for j in range(m)] for i in range(n)],dtype=np.float32)
    require(np.isfinite(seq).all(),"Nonfinite submitted pose")
    seq=seq.reshape(n,m,4,4).transpose(0,1,3,2)
    # Pose data are the actual submitted model-space matrices. Spring collision
    # spheres are transformed by the same published body matrices, not by a
    # future physics tick or the uncorrected gait.
    penetration=[]
    for _,tip,g in links:
        for k in g["colliderGroups"]:
            col=rig["colliderGroups"][k]; transform=seq[:,col["node"]]
            scale=np.linalg.norm(transform[:,:3,:3],axis=1).max(axis=1)
            for c in col["colliders"]:
                offset=np.array([c["offset"][a] for a in ("x","y","z")],dtype=np.float32)
                center=np.einsum("fij,j->fi",transform[:,:3,:3],offset)+transform[:,:3,3]
                radius=c["radius"]*scale+g["hitRadius"]
                distance=np.linalg.norm(seq[:,tip,:3,3]-center,axis=1)
                penetration.append(np.maximum(radius-distance,0))
    residual=np.max(penetration,axis=0) if penetration else np.zeros(n)
    held=[i for i in range(1,n) if trace[i][0]=="0"]
    changed_held={role:sum(not np.array_equal(seq[i,list(ids)],seq[i-1,list(ids)]) for i in held)
                 for role,ids in roles.items()}
    t=[list(map(int,trace[i])) for i in range(n)]
    return seq,dict(links=t[-1][1],simulation_ticks=t[-1][2],
                    reactions=t[-1][3],fallback_links=t[-1][4],held_frames=len(held),
                    changed_held_frames=changed_held,post_skin_max_penetration_mm=float(residual.max()*1000),
                    post_skin_frames_above_1mm=int(np.sum(residual>.001)))

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("logs",type=Path);ap.add_argument("combined_project",type=Path)
    ap.add_argument("receipt",type=Path);ap.add_argument("--suffix",default="")
    ap.add_argument("--require-secondary",action="store_true")
    ap.add_argument("--require-contact-quality",action="store_true",
                    help="Require planted support held median <=5 mm, core maximum <=65 mm")
    ap.add_argument("--require-spring-contact",action="store_true",
                    help="Require no rejected spring links and <=1 mm published collision residual")
    a=ap.parse_args()
    captures=[rows(a.logs/f"{name}{a.suffix}.log") for name in NAMES]
    data=[v[1] for v in captures]
    control=data[0]
    for name,d in zip(NAMES,data):
        require(d["StreetCamera"]==control["StreetCamera"],f"{name}: camera changed")
        require(d["StreetExpression"]==control["StreetExpression"],f"{name}: expression timing changed")
        require({i:v[:7] for i,v in d["Sole"].items()}=={i:v[:7] for i,v in control["Sole"].items()},f"{name}: root, logic or exposure changed")
    require(data[1]["Sole"]==control["Sole"],"Spring-only must not modify sole positions")
    require(data[2]["Sole"]==data[3]["Sole"],"Spring opt-in changed the support correction")
    require(data[2]["Sole"]!=control["Sole"],"No support correction visible in displayed sole samples")
    feet={name:summarize_feet(d) for name,d in zip(NAMES,data)}
    contact_pass=all(v["held"]["samples"]>=4 and v["all_core"]["samples"]>=4 and
                     v["held"]["median_mm"]<=5 and v["all_core"]["max_mm"]<=65
                     for v in feet["combined"])
    result=dict(frames=len(control["Sole"]),same_camera_root_grounding_pose_exposure_expression=True,
                spring_does_not_modify_support_foot=True,feet=feet,contact_quality_pass=contact_pass,artistic_acceptance=False)
    if a.require_secondary:
        nodes,rig,roles,links=mesh_rig(a.combined_project)
        matrix=[matrix_metrics(d,nodes,rig,roles,links) for d in data]
        info={name:m[1] for name,m in zip(NAMES,matrix)}
        arrays=[m[0] for m in matrix]
        for name in ("spring","combined"):
            m=info[name]
            require(m["links"]==len(links) and m["simulation_ticks"]==len(control["Sole"]),
                    f"{name}: not all secondary ticks ran")
            require(m["reactions"]>0,f"{name}: no secondary response")
        exposure_pass=all(not any(info[name]["changed_held_frames"].values()) for name in ("spring","combined"))
        spring_contact_pass=all(info[name]["fallback_links"]==0 and
                                info[name]["post_skin_frames_above_1mm"]==0 for name in ("spring","combined"))
        for name in ("base","support"):
            require(info[name]["links"]==info[name]["simulation_ticks"]==0,f"{name}: legacy control simulated springs")
        differences={}
        for role,ids in roles.items():
            idx=sorted(ids)
            difference=np.any(arrays[0][:,idx]!=arrays[1][:,idx],axis=(1,2,3))
            combined_difference=np.any(arrays[2][:,idx]!=arrays[3][:,idx],axis=(1,2,3))
            require(difference.any() and combined_difference.any(),f"No displayed {role} motion in one A/B")
            differences[role]={"spring_changed_frames":int(difference.sum()),"combined_changed_frames":int(combined_difference.sum())}
        result.update(secondary=info,changed_displayed_spring_nodes=differences,
                      secondary_exposure_pass=exposure_pass,spring_contact_pass=spring_contact_pass)
    a.receipt.write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps(result,indent=2))
    if a.require_secondary:
        require(exposure_pass,"Hair/skirt changed on held pose; inspect composition")
    if a.require_contact_quality:
        require(contact_pass,"Planted-foot core gate failed; inspect boundary spikes before acceptance")
    if a.require_spring_contact:
        require(a.require_secondary and spring_contact_pass,"Published spring contact/fallback gate failed")
if __name__=="__main__":main()
