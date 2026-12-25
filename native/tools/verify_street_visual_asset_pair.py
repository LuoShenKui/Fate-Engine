#!/usr/bin/env python3
"""Verify an asset-only street change against the exact same native runner."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import os
import subprocess
import hashlib
import math
from verify_street_presentation import traced,file_hashes

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("runtime","control","candidate","output"): p.add_argument(name,type=Path)
    a=p.parse_args()
    ex=a.runtime.resolve(strict=True)
    projects=[x.resolve(strict=True) for x in (a.control,a.candidate)]
    out=a.output.resolve()
    if any(out.is_relative_to(p.parent) for p in projects):
        p.error("evidence must be outside the projects")
    out.mkdir()
    hashes=[file_hashes(p.parent) for p in projects]
    configs=[(name,proj,action) for name,proj in zip(("control","candidate"),projects)
             for action in ("walk","sprint","presentation")]
    def run(config):
        name,proj,action=config
        env=dict(os.environ,FATE_NATIVE_SMOKE_SOLE_TRACE="1",
            FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH",
            FATE_NATIVE_SMOKE_STREET_CAMERA="orbit-wide")
        if action=="presentation":
            env["FATE_NATIVE_SMOKE_STREET_PRESENTATION"]="toggle"
        else:
            env["FATE_NATIVE_SMOKE_STREET_MOODS"]="cycle"
            if action=="sprint": env["FATE_NATIVE_SMOKE_STREET_SPRINT"]="sprint"
        log=out/f"{name}-{action}.log"
        with log.open("w") as stream:
            subprocess.run([ex,"--smoke-project-headless",proj],env=env,cwd=out,
                stdout=stream,stderr=subprocess.STDOUT,timeout=180,check=True)
        return (name,action),log.read_text()
    with ThreadPoolExecutor(2) as pool: res=dict(pool.map(run,configs))
    if hashes!=[file_hashes(p.parent) for p in projects]:
        raise RuntimeError("source project modified")
    report={}
    for action in ("walk","sprint","presentation"):
        control=res["control",action]; updated=res["candidate",action]
        for prefix in ("Sole","StreetCamera"):
            x,y=traced(control,prefix),traced(updated,prefix)
            if len(x)!=168 or x!=y: raise RuntimeError(f"{action} {prefix} changed")
        if action=="presentation":
            a,b=traced(control,"StreetPresentation"),traced(updated,"StreetPresentation")
            if len(a)!=168 or a!=b: raise RuntimeError("presentation cadence changed")
            for result in (control,updated):
                summary,=[l for l in result.splitlines() if l.startswith("StreetPresentationSummary,")]
                _,changed,exact=summary.split(",")
                if int(changed)<32 or exact!="1": raise RuntimeError("F10 failed A/B/A")
        else:
            a,b=traced(control,"StreetMood"),traced(updated,"StreetMood")
            if len(a)!=168 or a!=b: raise RuntimeError("mood cadence changed")
            if set(int(v[0]) for v in b.values())!={0,1,2,3,4}: raise RuntimeError("missing mood")
        cam=traced(updated,"StreetCamera")
        def yaw(row):
            _,x,_,z,tx,_,tz=map(float,row)
            return math.atan2(tx-x,tz-z)
        turns=[yaw(r) for r in cam.values()]
        sweep=math.degrees(sum(math.remainder(b-a,math.tau) for a,b in zip(turns,turns[1:])))
        if sweep<360: raise RuntimeError("incomplete camera orbit")
        report[action]={"frames":168,"sweep_degrees":sweep,"root_camera_sole_pose_cadence_exact":True}
    report["runtime_sha256"]=hashlib.sha256(ex.read_bytes()).hexdigest()
    (out/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))

if __name__=="__main__":
    main()
