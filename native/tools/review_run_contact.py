#!/usr/bin/env python3
"""Compare the real published mesh soles of phase-calibrated native runs."""
import argparse
import json
import math
import statistics
from pathlib import Path
from review_street_character_motion import (rows,summarize_feet,summarize_contact_height,
                                             mesh_rig,matrix_metrics,require)

def all_eligible_steps(data,windows):
    result={}
    for side,(lo,hi) in enumerate(windows):
        eligible=[];active=0
        for i in range(1,len(data["Sole"])):
            support=data.get("Support",{})
            if not all(k in support for k in (i-1,i)):continue
            states=[list(map(float,support[k])) for k in (i-1,i)]
            if not all(lo<=v[0]<=hi and v[1]==1 for v in states):continue
            a,b=[list(map(float,data["Sole"][k])) for k in (i-1,i)]
            if min(a[1],b[1])!=1 or min(a[2],b[2])<.5:continue
            active+=all(v[2+side]==1 for v in states)
            toe=10+6*side
            eligible.append(1000*math.hypot(b[toe]-a[toe],b[toe+2]-a[toe+2]))
        result[("left","right")[side]]=dict(samples=len(eligible),support_applied=active,
            median_mm=statistics.median(eligible) if eligible else None,max_mm=max(eligible,default=None))
    return result

def review(logs,project,windows):
    nodes,rig,roles,links=mesh_rig(project)
    result={};control=None
    for name,path in logs.items():
        _,d=rows(path)
        current={label:d[label] for label in ("StreetCamera","StreetExpression")}
        current["SoleLogic"]={i:v[:7] for i,v in d["Sole"].items()}
        if control is None:control=current
        require(control==current,"Root, grounding, camera or facial exposure changed: "+name)
        _,motion=matrix_metrics(d,nodes,rig,roles,links)
        feet=summarize_feet(d,windows)
        height=summarize_contact_height(d,windows)
        eligible=all_eligible_steps(d,windows)
        legacy_gate=all(f["held"]["samples"]>=4 and f["all_core"]["samples"]>=4 and
                        f["held"]["median_mm"]<=5 and f["all_core"]["max_mm"]<=65 for f in feet)
        height_gate=all(v["samples"]>=4 and v["max_mm"]<=10 and v["min_mm"]>=-.1
                        for v in height["feet"].values()) and height["max_penetration_mm"]<=.1
        spring_gate=(motion["links"]==len(links) and motion["simulation_ticks"]==len(d["Sole"]) and
                     motion["fallback_links"]==0 and motion["post_skin_frames_above_1mm"]==0 and
                     not any(motion["changed_held_frames"].values()))
        full_coverage_gate=all(v["samples"]>=4 and v["support_applied"]==v["samples"] and v["max_mm"]<=65
                               for v in eligible.values())
        result[name]=dict(feet=feet,height=height,all_eligible_core=eligible,secondary=motion,
                          full_coverage_gate=full_coverage_gate,
                          existing_contact_gate=legacy_gate,contact_height_gate=height_gate,
                          spring_gate=spring_gate,artistic_acceptance=False)
    return result

def main():
    a=argparse.ArgumentParser(description=__doc__)
    a.add_argument("project",type=Path)
    a.add_argument("receipt",type=Path)
    a.add_argument("logs",type=Path,nargs="+")
    a.add_argument("--windows",type=float,nargs=4,required=True,
                   metavar=("LEFT_START","LEFT_END","RIGHT_START","RIGHT_END"),
                   help="Fixed physical contact assessment intervals chosen before comparing candidates")
    a.add_argument("--require-candidate",action="append",default=[],
                   help="Require existing contact, new height and composed spring gates for named log stems")
    p=a.parse_args()
    require(len({x.stem for x in p.logs})==len(p.logs),"Duplicate log stems")
    result=review({x.stem:x for x in p.logs},p.project,(p.windows[:2],p.windows[2:]))
    p.receipt.write_text(json.dumps(result,indent=2)+"\n")
    for name,r in result.items():
        print(name,"contact",r["existing_contact_gate"],"height",r["contact_height_gate"],"spring",r["spring_gate"],
              "full coverage",r["full_coverage_gate"],"all eligible",r["all_eligible_core"])
    for name in p.require_candidate:
        r=result[name]
        require(r["existing_contact_gate"] and r["contact_height_gate"] and r["spring_gate"] and r["full_coverage_gate"],"Candidate gate failed: "+name)
if __name__=="__main__":main()
