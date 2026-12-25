#!/usr/bin/env python3
"""Compare actual native runtime camera and pose traces on the same street."""
import argparse
import json
import math
import os
from pathlib import Path
import subprocess
from verify_street_presentation import traced, file_hashes

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("runtime","control","authored","output"):
        parser.add_argument(key,type=Path)
    a=parser.parse_args()
    projects=[p.resolve(strict=True) for p in (a.control,a.authored)]
    out=a.output.resolve()
    if any(out.is_relative_to(p.parent) for p in projects):
        parser.error("Evidence must be outside projects")
    out.mkdir()
    sources=[file_hashes(p.parent) for p in projects]
    traces={}
    for name,project in zip(("legacy","authored"),projects):
        for mode in ("fixed-wide","orbit-wide"):
            env=dict(os.environ,FATE_NATIVE_SMOKE_SOLE_TRACE="1",
                FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH",
                FATE_NATIVE_SMOKE_STREET_CAMERA=mode)
            log=out/f"{name}-{mode}.log"
            with log.open("w") as stream:
                subprocess.run([a.runtime.resolve(),"--smoke-project-headless",project],
                    cwd=out,env=env,stdout=stream,stderr=subprocess.STDOUT,timeout=120,check=True)
            text=log.read_text()
            traces[name,mode]=(traced(text,"StreetCamera"),traced(text,"Sole"))
    if sources!=[file_hashes(p.parent) for p in projects]:
        raise RuntimeError("Runtime altered project")
    base=traces["legacy","fixed-wide"][1]
    report={}
    for (name,mode),(cams,soles) in traces.items():
        if list(cams)!=list(range(168)) or list(soles)!=list(range(168)):
            raise RuntimeError("Incomplete trace")
        if soles!=base:
            raise RuntimeError("Changed root, grounding, cadence, or sole sample")
        def angles(row):
            _,x,y,z,tx,ty,tz=map(float,row)
            dx,dy,dz=tx-x,y-ty,tz-z
            return math.atan2(dx,dz), math.atan2(dy,math.hypot(dx,dz))
        yaw,pitch=map(math.degrees,angles(cams[0]))
        expected=(90,11) if name=="authored" else (0,math.degrees(.47))
        if abs(yaw-expected[0])>.1 or abs(pitch-expected[1])>.1:
            raise RuntimeError(f"Initial lens {name}: {yaw},{pitch}, expected {expected}")
        bearings=[angles(row)[0] for row in cams.values()]
        sweep=math.degrees(sum(math.remainder(b-a,math.tau) for a,b in zip(bearings,bearings[1:])))
        if (mode=="orbit-wide" and sweep<360) or (mode=="fixed-wide" and abs(sweep)>.01):
            raise RuntimeError(f"Unexpected sweep {name}/{mode}: {sweep}")
        report[f"{name}-{mode}"]={"initial_yaw":yaw,"initial_pitch":pitch,"sweep_degrees":sweep}
    report["identical_soles_root_and_pose_168_frames"]=True
    (out/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))

if __name__=="__main__":
    main()
