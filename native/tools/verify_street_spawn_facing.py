#!/usr/bin/env python3
"""Verify independent player bearing on real idle orbit and movement traces."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import math
import os
from pathlib import Path
import subprocess
from verify_street_presentation import traced,file_hashes

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for key in ("runtime","control","authored","output"):
        p.add_argument(key,type=Path)
    a=p.parse_args()
    exe=a.runtime.resolve(strict=True)
    projects=[p.resolve(strict=True) for p in (a.control,a.authored)]
    out=a.output.resolve()
    if any(out.is_relative_to(p.parent) for p in projects):
        p.error("evidence outside projects required")
    out.mkdir()
    before=[file_hashes(p.parent) for p in projects]
    configs=[("legacy-idle",projects[0],True,False),
             ("authored-idle",projects[1],True,False),
             ("authored-orbit",projects[1],True,True),
             ("legacy-move",projects[0],False,False),
             ("authored-move",projects[1],False,False)]
    def replay(c):
        name,project,idle,orbit=c
        env=dict(os.environ,FATE_NATIVE_SMOKE_SOLE_TRACE="1",
                 FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH",
                 FATE_NATIVE_SMOKE_STREET_CAMERA="orbit-wide" if orbit else "fixed-wide")
        if idle: env["FATE_NATIVE_SMOKE_STREET_IDLE_ORBIT"]="1"
        path=out/(name+".log")
        with path.open("w") as log:
            subprocess.run([exe,"--smoke-project-headless",project],env=env,cwd=out,
                stdout=log,stderr=subprocess.STDOUT,timeout=120,check=True)
        content=path.read_text()
        soles,cams=traced(content,"Sole"),traced(content,"StreetCamera")
        if list(soles)!=list(range(168)) or list(cams)!=list(range(168)):
            raise RuntimeError("incomplete trace: "+name)
        return name,(soles,cams)
    with ThreadPoolExecutor(2) as pool:
        results=dict(pool.map(replay,configs))
    if before!=[file_hashes(p.parent) for p in projects]:
        raise RuntimeError("project changed while playing")
    a,c=results["legacy-idle"];b,d=results["authored-idle"];o,oc=results["authored-orbit"]
    def root(row): return row[:3]+row[4:7]
    def compare_roots(x,y): return all(root(x[i])==root(y[i]) for i in x)
    if c!=d or not compare_roots(a,b) or b!=o:
        raise RuntimeError("heading altered camera, physics, or orbit altered idle pose")
    yaw_a=float(a[0][3]);yaw_b=float(b[0][3])
    if abs(math.remainder(yaw_b-yaw_a+math.pi/2,math.tau))>1e-5 or any(row[3]!=b[0][3] for row in o.values()):
        raise RuntimeError("authored heading not independent of idle orbit")
    def bearing(row):
        _,x,_,z,tx,_,tz=map(float,row)
        return math.atan2(tx-x,tz-z)
    vals=list(map(bearing,oc.values()))
    swept=math.degrees(sum(math.remainder(y-x,math.tau) for x,y in zip(vals,vals[1:])))
    if swept<360: raise RuntimeError("incomplete camera orbit")
    m,mc=results["legacy-move"];n,nc=results["authored-move"]
    if mc!=nc or not compare_roots(m,n):
        raise RuntimeError("movement changed root, cadence, or camera")
    moving=[i for i in m if float(m[i][2])>.08]
    if not moving or any(m[i][3]!=n[i][3] for i in moving):
        raise RuntimeError("movement did not take control of facing")
    # Shoe markers must match on the actual common sustained gait, rather than
    # pretending the deliberately changed initial turn is the same pose.
    last=moving[-60:]
    same=sum(m[i][7:]==n[i][7:] for i in last)
    if same!=len(last): raise RuntimeError(f"gait soles diverged after turn: {same}/{len(last)}")
    report={"initial_model_legacy_rad":yaw_a,"initial_model_authored_rad":yaw_b,
        "idle_orbit_degrees":swept,"idle_pose_independent_of_camera":True,
        "world_root_grounding_and_cadence_exact":True,"moving_facing_equal_frames":len(moving),
        "sustained_gait_sole_marker_exact_frames":same}
    (out/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))

if __name__=="__main__":
    main()
