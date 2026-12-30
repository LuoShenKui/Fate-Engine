#!/usr/bin/env python3
"""Compare actual Move-only native orbit raster and exact protected runtime traces.

This reports visible changed pixels per sampled gait phase; it cannot decide
animation quality or infer improvement from an unchanged sampled image.
"""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import numpy as np
from contextlib import nullcontext

FRAMES=(26,40,49,60,71,82,93,105,118,140,155,167)
PROTECTED={"Sole":168,"Gait":168,"Support":168,"SupportSolve":336,"StreetCamera":168,
           "StreetJoltCloth":168,"StreetGarmentContact":168,"StreetExpression":168}


def require(value, message):
    if not value:
        raise ValueError(message)


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def checked_move(project):
    project=project.resolve(strict=True)
    doc=json.loads(project.read_text())
    move=doc["character"]["locomotion"].pop("move")
    path=project.parent/move["path"]
    require(not Path(move["path"]).is_absolute() and ".." not in Path(move["path"]).parts and
            path.resolve(strict=True)==path and path.is_file() and not path.is_symlink(),
            "unsafe signed Move path")
    require(sha(path)==move["sha256"], "signed Move digest mismatch")
    return doc,move["sha256"]


def verify(a):
    require(not a.output.exists(), "new comparison receipt required")
    baseline,old_sha=checked_move(a.baseline_project)
    candidate,new_sha=checked_move(a.candidate_project)
    require(baseline==candidate and old_sha!=new_sha, "expected only distinct signed Move link")
    old=a.baseline_log.read_text().splitlines()
    new=a.candidate_log.read_text().splitlines()
    counts={}
    physical_response={}
    for tag,n in PROTECTED.items():
        x=[row for row in old if row.startswith(tag+",")]
        y=[row for row in new if row.startswith(tag+",")]
        require(len(x)==len(y)==n, f"incomplete native trace: {tag}")
        changed=sum(i!=j for i,j in zip(x,y))
        if changed and a.reviewed_waist_response and tag in {"StreetJoltCloth","StreetGarmentContact"}:
            # An explicitly authored upper-body/waist shape change can
            # physically alter the garment response; preserve the full
            # existing strict physical verifier below and disclose every
            # differing row. The default exact-recovery comparison stays.
            physical_response[tag]=changed
        else:
            require(not changed, f"protected native trace changed: {tag}")
            counts[tag]=n
    def headers(log):
        rows=[line.split(",")[1:] for line in log if line.startswith("StreetPoseCapture,")]
        require([int(r[0]) for r in rows]==list(FRAMES), "missing actual capture frame sequence")
        require("StreetPoseCaptureResolution,1280,720" in log, "incorrect native dimensions")
        return rows
    old_entries,new_entries=headers(old),headers(new)
    previous_entries=None
    require(bool(a.previous_log)==bool(a.previous_captures),"previous V1 log and captures must be supplied together")
    if a.previous_log:previous_entries=headers(a.previous_log.read_text().splitlines())
    gait={int(r[0]):r[1:] for r in [line.split(",")[1:] for line in new if line.startswith("Gait,")]}
    sole={int(r[0]):r[1:] for r in [line.split(",")[1:] for line in new if line.startswith("Sole,")]}
    result=[]
    previous_context=(a.previous_captures/"pose.rgba").open("rb") if a.previous_captures else nullcontext(None)
    with (a.baseline_captures/"pose.rgba").open("rb") as left,(a.candidate_captures/"pose.rgba").open("rb") as right,previous_context as previous:
        for index,(frame,base_entry,new_entry) in enumerate(zip(FRAMES,old_entries,new_entries)):
            first,second=left.read(1280*720*4),right.read(1280*720*4)
            for raw,entry in ((first,base_entry),(second,new_entry)):
                require(len(raw)==1280*720*4 and hashlib.sha256(raw).hexdigest()==entry[-1],
                        f"native frame raw digest mismatch: {frame}")
            x=np.frombuffer(first,np.uint8).reshape(720,1280,4)
            y=np.frombuffer(second,np.uint8).reshape(720,1280,4)
            mask=np.any(x!=y,axis=2)
            pixels=int(mask.sum())
            yy,xx=np.where(mask)
            bbox=[int(xx.min()),int(yy.min()),int(xx.max())+1,int(yy.max())+1] if pixels else None
            row={"frame":frame,"phase":float(gait[frame][0]),"move_weight":float(gait[frame][1]),
                           "moving":bool(int(gait[frame][2])),"authored_publication":bool(int(sole[frame][0])),
                           "changed_pixels":pixels,"fraction":pixels/(1280*720),"difference_bbox":bbox}
            if previous:
                raw=previous.read(1280*720*4)
                require(len(raw)==len(first) and hashlib.sha256(raw).hexdigest()==previous_entries[index][-1],
                        f"previous actual native frame digest mismatch: {frame}")
                prior=np.frombuffer(raw,np.uint8).reshape(720,1280,4)
                row["changed_pixels_vs_previous"]=int(np.any(prior!=y,axis=2).sum())
            result.append(row)
        require(not left.read(1) and not right.read(1) and (not previous or not previous.read(1)),"unexpected raw data")
    require(any(r["moving"] and r["changed_pixels"] for r in result),"no visible changed moving capture")
    orbit=a.output.with_suffix(".orbit.json")
    subprocess.run([sys.executable,str(Path(__file__).with_name("verify_original_runtime_orbit.py")),
                    str(a.candidate_log),str(a.candidate_captures),str(orbit)],check=True)
    out={"baseline_project_sha256":sha(a.baseline_project),"candidate_project_sha256":sha(a.candidate_project),
         "baseline_move_sha256":old_sha,"candidate_move_sha256":new_sha,
         "baseline_pose_raw_sha256":sha(a.baseline_captures/"pose.rgba"),
         "candidate_pose_raw_sha256":sha(a.candidate_captures/"pose.rgba"),
         "protected_trace_exact_rows":counts,
         "candidate_actual_orbit_receipt_sha256":sha(orbit),
         "changed_sampled_frames":sum(r["changed_pixels"]>0 for r in result),
         "unchanged_sampled_frames":[r["frame"] for r in result if not r["changed_pixels"]],
         "frames":result,"artistic_acceptance":False,
         "scope":"actual matched native raster change, not visual quality assessment"}
    if a.reviewed_waist_response:out["reviewed_physical_response_differing_rows"]=physical_response
    a.output.write_text(json.dumps(out,indent=2)+"\n")
    print(json.dumps(out,indent=2))


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for key in ("baseline_project","candidate_project","baseline_log","candidate_log",
                "baseline_captures","candidate_captures","output"):
        p.add_argument(key,type=Path)
    p.add_argument("--reviewed-waist-response", action="store_true", help="Explicitly classify changed cloth/contact rows separately; unchanged original strict physical/sole gate still mandatory")
    p.add_argument("--previous-log",type=Path)
    p.add_argument("--previous-captures",type=Path)
    verify(p.parse_args())
