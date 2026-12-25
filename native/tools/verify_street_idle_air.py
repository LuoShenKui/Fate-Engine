#!/usr/bin/env python3
"""Exercise both the old placeholder and authored Idle/Air in the actual runtime."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import math
import os
from pathlib import Path
import statistics
import subprocess
import tempfile
from verify_street_presentation import traced, file_hashes

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("runtime","control","candidate","output"):
        parser.add_argument(name,type=Path)
    args=parser.parse_args()
    exe=args.runtime.resolve(strict=True)
    projects=[p.resolve(strict=True) for p in (args.control,args.candidate)]
    output=(Path(tempfile.mkdtemp(prefix="fate-idle-air-"))/"proof" if args.output==Path("-") else args.output.resolve())
    if any(output.is_relative_to(p.parent) for p in projects):
        parser.error("Evidence must be outside either project")
    output.mkdir()
    before=[file_hashes(p.parent) for p in projects]
    def replay(pair):
        name,project=pair
        env=dict(os.environ,FATE_NATIVE_SMOKE_SOLE_TRACE="1",
                 FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH",
                 FATE_NATIVE_SMOKE_STREET_CAMERA="fixed-wide",
                 FATE_NATIVE_SMOKE_STREET_IDLE_AIR="1")
        with (output/f"{name}.log").open("w") as log:
            subprocess.run([exe,"--smoke-project-headless",project],cwd=output,env=env,
                           stdout=log,stderr=subprocess.STDOUT,timeout=480,check=True)
        return (output/f"{name}.log").read_text()

    with ThreadPoolExecutor(2) as pool:
        a,b=pool.map(replay,zip(("control","candidate"),projects))
    if before!=[file_hashes(p.parent) for p in projects]:
        raise ValueError("Playback modified source files")
    rows=[traced(log,"Sole") for log in (a,b)]
    states=[traced(log,"StreetIdleAir") for log in (a,b)]
    camera=[traced(log,"StreetCamera") for log in (a,b)]
    if any(list(r)!=list(range(360)) for r in rows+states+camera):
        raise ValueError("Incomplete 360-frame replay")
    if states[0]!=states[1] or camera[0]!=camera[1]:
        raise ValueError("Changed state timing or camera")
    if any(r[0:7]!=rows[1][i][0:7] for i,r in rows[0].items()):
        raise ValueError("Changed published cadence, root or grounding")
    if set(v[0] for v in states[1].values())!={"0","1","2"}:
        raise ValueError("All Idle/Move/Air states must execute")
    def sample(r,frames):
        selected=[list(map(float,r[i])) for i in frames]
        # Project the toe-to-toe vector onto actual actor heading, not global Z:
        # mtxSRT(yaw) maps local +Z to (-sin(yaw),0,cos(yaw)).
        spread=[abs(-(v[10]-v[16])*math.sin(v[3])+
                    (v[12]-v[18])*math.cos(v[3])) for v in selected]
        # Quantize root-relative marker coordinates to millimeters. Float noise
        # and tiny Jolt root motion cannot make a static placeholder animate.
        foot_gap=[abs(v[8]-v[11])+abs(v[14]-v[17]) for v in selected]
        relative={tuple(round((x-v[4+i%3])*1000) for i,x in enumerate(v[7:]))
                  for v in selected}
        return dict(median_toe_stagger_m=statistics.median(spread),
                    median_heel_toe_height_difference_m=statistics.median(foot_gap),
                    distinct_root_relative_sole_samples_mm=len(relative))
    idle_frames=range(40,110)
    stopped_frames=range(210,237)
    initial=[sample(r,idle_frames) for r in rows]
    stopped=[sample(r,stopped_frames) for r in rows]
    if (initial[1]["median_toe_stagger_m"]>=initial[0]["median_toe_stagger_m"]*.5 or
        initial[0]["distinct_root_relative_sole_samples_mm"]!=1 or
        initial[1]["distinct_root_relative_sole_samples_mm"]<5 or
        stopped[1]["median_toe_stagger_m"]>=stopped[0]["median_toe_stagger_m"]*.5):
        raise ValueError("Authored idle must reduce frozen gait stagger")
    airborne=[i for i,v in states[1].items() if v[0]=="2" and rows[1][i][1]=="0"]
    if len(airborne)<5 or not any(rows[0][i][7:]!=rows[1][i][7:] for i in airborne):
        raise ValueError("No distinct airborne mesh motion")
    # Nonzero foot-gap does not constitute planted-foot acceptance.
    report=dict(runtime_sha256=sha256(exe.read_bytes()).hexdigest(),frames_per_run=360,
                actual_airborne_frames=len(airborne),same_root_camera_grounding_and_timing=True,
                initial_idle=initial,stopped_idle=stopped,
                source_files_unchanged=[len(p) for p in before],
                foot_contact_visual_acceptance=False)
    (output/"report.json").write_text(json.dumps(report,indent=2)+"\n")
    print(json.dumps(report,indent=2))

if __name__=="__main__":
    main()
