#!/usr/bin/env python3
"""Cook two pinned VRMs through native authoring and verify their starting bearings."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import math
import os
from pathlib import Path
import subprocess
import shutil
import sys

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tests"))
from native_editor_doorless_play_test import stage
from verify_street_presentation import traced

def main():
    p=argparse.ArgumentParser(description=__doc__)
    for key in ("driver","runtime","source","shino","fumiriya","walk","decoder","output"):
        p.add_argument(key,type=Path)
    a=p.parse_args()
    for key,value in vars(a).items(): setattr(a,key,value.resolve())
    a.output.mkdir()
    def verify(pair):
        name,model=pair
        project,recipe=stage(a.output/name,a.source)
        def run(label,*args,env=None):
            with (a.output/f"{name}-{label}.log").open("w") as log:
                subprocess.run(args,env=env,stdout=log,stderr=subprocess.STDOUT,
                               check=True,timeout=120)
            return (a.output/f"{name}-{label}.log").read_text()
        raw=a.output/name/(name+".vrm")
        shutil.copyfile(model,raw)
        run("import",a.driver,project,raw,"raw-retarget")
        raw.unlink()
        run("bind",a.driver,project,model,"player-success")
        clip=project.parent/"same-source-walk.motion.json"
        run("retarget",sys.executable,"-B",a.source/"tools/native_motion/retarget_mesh2motion_walk.py",
            a.walk,model,a.decoder,clip,"--target",name)
        track=json.loads(clip.read_bytes())["tracks"][0]
        constant={"version":1,"duration_seconds":1,"tracks":[
            {"node":track["node"],"rotation_xyzw":[track["rotation_xyzw"][0]]}]}
        for role in ("idle","air"):
            (project.parent/f"{role}.motion.json").write_text(json.dumps(constant))
        run("motion",a.driver,project,clip.name,"motion-retarget")
        env=dict(os.environ,FATE_NATIVE_SMOKE_SOLE_TRACE="1",
                 FATE_NATIVE_SMOKE_SOLE_MATERIAL={"shino":"F00_001_01_Shoes_01_CLOTH",
                     "fumiriya":"M00_001_01_Shoes_01_CLOTH"}[name],
                 FATE_NATIVE_SMOKE_STREET_CAMERA="fixed-wide",FATE_NATIVE_SMOKE_STREET_IDLE_ORBIT="1")
        base=json.loads(recipe.read_bytes())
        control=traced(run("legacy",a.runtime,"--smoke-project-headless",project,env=env),"Sole")
        results={}
        for degrees in (-180,-90,90,180):
            candidate=dict(base,player_spawn_facing_degrees=degrees)
            recipe.write_text(json.dumps(candidate))
            rows=traced(run(f"yaw-{degrees}",a.runtime,"--smoke-project-headless",project,env=env),"Sole")
            if len(rows)!=168 or len(control)!=168:
                raise RuntimeError("missing rig trace")
            if any(r[:3]+r[4:7]!=control[i][:3]+control[i][4:7] for i,r in rows.items()):
                raise RuntimeError("rig physics or cadence changed")
            yaw=float(rows[0][3])
            error=math.remainder(yaw-float(control[0][3])+math.radians(degrees),math.tau)
            if abs(error)>1e-5 or any(r[3]!=rows[0][3] for r in rows.values()):
                raise RuntimeError(f"{name}: invalid initial world bearing {degrees}")
            results[degrees]=yaw
        return name,results
    with ThreadPoolExecutor(2) as pool:
        report=dict(pool.map(verify,(("shino",a.shino),("fumiriya",a.fumiriya))))
    (a.output/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))

if __name__=="__main__":
    main()
