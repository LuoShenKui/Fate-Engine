#!/usr/bin/env python3
"""Compare one native project with and without the live F10 presentation overlay."""
import argparse
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import subprocess


def traced(log, name):
    prefix=name+","
    rows=[line.split(",")[1:] for line in log.splitlines() if line.startswith(prefix)]
    return {int(row[0]):row[1:] for row in rows}


def file_hashes(directory):
    return {p.relative_to(directory):sha256(p.read_bytes()).hexdigest()
            for p in directory.rglob("*") if p.is_file()}


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for argument in ("runtime","project","output"):
        parser.add_argument(argument,type=Path)
    config=parser.parse_args()
    exe,project=(p.resolve(strict=True) for p in (config.runtime,config.project))
    output=config.output.resolve()
    if output==project.parent or output.is_relative_to(project.parent):
        parser.error("Evidence must be outside the source project")
    output.mkdir()
    before=file_hashes(project.parent)

    def replay(mode):
        env=dict(os.environ,FATE_NATIVE_SMOKE_SOLE_TRACE="1",
                 FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH",
                 FATE_NATIVE_SMOKE_STREET_CAMERA="orbit-eye",
                 FATE_NATIVE_SMOKE_STREET_PRESENTATION=mode)
        with (output/f"{mode}.log").open("w") as log:
            subprocess.run([exe,"--smoke-project-headless",project],cwd=output,
                           env=env,stdout=log,stderr=subprocess.STDOUT,timeout=480,check=True)
        return (output/f"{mode}.log").read_text()

    with ThreadPoolExecutor(2) as pool:
        control,toggle=pool.map(replay,("control","toggle"))
    if before!=file_hashes(project.parent):
        raise ValueError("The comparison wrote to the original project")
    original,changing=(traced(log,"StreetPresentation") for log in (control,toggle))
    if list(original)!=list(range(168)) or list(changing)!=list(original):
        raise ValueError("Expected 168 real frames in both play sessions")
    for frame,(plain,published,authored) in changing.items():
        expected_plain=45<=frame<96
        if (original[frame][0]!="0" or original[frame][1]!=authored or
                bool(int(plain))!=expected_plain or
                bool(int(published))!=(expected_plain or frame==96 or authored=="1")):
            raise ValueError(f"Unexpected live or authored pose cadence on frame {frame}")
    camera_before,camera_after=(traced(log,"StreetCamera") for log in (control,toggle))
    root_before,root_after=(traced(log,"Sole") for log in (control,toggle))
    if len(camera_before)!=168 or camera_before!=camera_after or len(root_before)!=168 or root_before.keys()!=root_after.keys():
        raise ValueError("Camera or root trace incomplete or changed")
    # Discard only the displayed-pose bit and sole marker coordinates;
    # root speed/facing, ground state and all three world positions must agree.
    if any(row[1:7]!=root_after[frame][1:7] for frame,row in root_before.items()):
        raise ValueError("Player physics changed during non-persistent presentation")
    old,new=(traced(log,"StreetPresentationPixels") for log in (control,toggle))
    if old.keys()!=new.keys() or set(old)!={44,60,94,96,105}:
        raise ValueError("Missing GPU comparisons")
    for frame in old:
        if (old[frame]!=new[frame])!=(45<=frame<96):
            raise ValueError(f"Incorrect visual comparison/restore on frame {frame}")
    mood=lambda s:[x for x in s.splitlines() if x.startswith(("Fidelity: ","Character mood: "))]
    if len(mood(control))!=2 or mood(control)!=mood(toggle):
        raise ValueError("Expected untouched fidelity and mood selection")
    if [x for x in toggle.splitlines() if x.startswith("Character presentation: ")]!=[
            "Character presentation: Plain 3D","Character presentation: Authored NPR"]:
        raise ValueError("Repeated keypress was not ignored or failed to restore")
    same_tick=[]
    for log in (control,toggle):
        line,=[x for x in log.splitlines() if x.startswith("StreetPresentationSummary,")]
        _,changed,exact=line.split(",")
        if int(changed)<32 or exact!="1":
            raise ValueError("Same pose, same light and same view must A/B/A exactly")
        same_tick.append(int(changed))
    (output/"report.json").write_text(json.dumps({
        "runtime_sha256":sha256(exe.read_bytes()).hexdigest(),
        "frames_per_run":168,"plain_continuous_frames":51,
        "authored_pose_publications":sum(row[2]=="1" for row in original.values()),
        "camera_root_and_grounding_exact":True,
        "pixels_restored_on_first_frame_back":96,
        "same_tick_changed_pixels":same_tick,
        "repeat_key_and_style_changes_blocked_during_comparison":True,
        "source_files_unchanged":len(before),
    },indent=2)+"\n")


if __name__=="__main__":
    main()
