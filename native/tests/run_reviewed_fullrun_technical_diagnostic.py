#!/usr/bin/env python3
"""Direct private reviewed fullrun technical composition; no new default/approval.

One actual native editor run captures the 168/336 rollout, reviewed root/
sole, mono/stereo and final CPU submitted body geometry. Separate verifier
receipts and failures are retained. This does not register a green CTest.
"""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess
import sys


def digest(path):
    with path.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()


def inventory(root):
    out={}
    for p in root.rglob("*"):
        if p.is_symlink():raise ValueError("nonlocal staged fixture")
        if p.is_file():out[str(p.relative_to(root))]=digest(p)
    return out


def run(cmd,path,env,cwd,timeout):
    with path.open("xb") as f:
        try:rc=subprocess.run(cmd,cwd=cwd,env=env,stdout=f,stderr=subprocess.STDOUT,timeout=timeout).returncode
        except subprocess.TimeoutExpired:rc=None;f.write(b"\nActual diagnostic timed out.\n")
        except OSError as e:rc=None;f.write(str(e).encode())
    return {"exit":rc,"log_sha256":digest(path)}


def observed_original_hand(lines):
    # Partial data is diagnostic only: never infer clearance from no rows or
    # incomplete native frames. Keep exact earliest actual collision plus
    # all finite integer rows for incident localization on structural failure.
    hand=[]; invalid=0; summaries=[]
    for line in lines:
        if line.startswith("OriginalHandGarmentAuditSummary,"):
            summaries.append(line.split(",")[1:]);continue
        if not line.startswith("OriginalHandGarmentContact,"):continue
        try: row=tuple(map(int,line.split(",")[1:]))
        except ValueError: invalid+=1;continue
        if len(row)!=5:invalid+=1;continue
        frame,side,slot,triangles,pairs=row
        if not(0<=frame<168 and side in (0,1) and slot>=0 and triangles>0 and pairs>=0):
            invalid+=1;continue
        hand.append(row)
    keys={(f,s,g) for f,s,g,_,_ in hand}
    collision=next((dict(frame=f,side=s,garment_slot=g,indexed_triangles=t,pairs=p)
                    for f,s,g,t,p in hand if p>0),None)
    return {"observed_only_not_acceptance":True,"valid_rows":len(hand),
            "invalid_rows":invalid,"duplicate_frame_side_slot_rows":len(hand)-len(keys),
            "distinct_observed_frames":len({r[0] for r in hand}),
            "fully_observed_expected_bilateral_frames":sum((f,0,0) in keys and (f,1,0) in keys for f in range(168)),
            "first_actual_contact":collision,"observed_peak_pairs":max((r[4] for r in hand),default=None),
            "observed_triangles_per_side_slot":{str((s,g)):sorted({r[3] for r in hand if r[1:3]==(s,g)})
                for s,g in sorted({r[1:3] for r in hand})},"raw_summaries":summaries}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("editor","project","blender","out"):p.add_argument(name,type=Path)
    for key in ("editor","kernel","project","move"):
        p.add_argument("--"+key+"-sha256",required=True)
    p.add_argument("--original-hand-audit",action="store_true",help="require newer editor-only original bilateral hand recorder")
    a=p.parse_args()
    editor=a.editor.resolve(strict=True);project=a.project.resolve(strict=True);blender=a.blender.resolve(strict=True);out=a.out.resolve()
    if out.exists() or out.is_relative_to(project.parent):raise ValueError("new private output outside staged inputs required")
    kernel=editor.parent/"fate_world_kernel"
    if digest(editor)!=a.editor_sha256 or digest(kernel)!=a.kernel_sha256 or digest(project)!=a.project_sha256:
        raise ValueError("exact archived binary/kernel or diagnostic Project SHA mismatch")
    # Explicit exact approved private technical diagnostic only.
    if a.project_sha256!="d8b35576453b8bf083f17dec372026dcd234ed4088667c1e542027ba49f874e7" or a.move_sha256!="dde578faadef802b79caa4b3878d2efa54e604fcd33ed7dc304195daf89ff6e9":
        raise ValueError("this run is limited to the explicit approved technical diagnostic")
    audit_dir=Path(__file__).resolve().parents[1]/"authoring/character"
    sys.path.insert(0,str(audit_dir))
    from verify_reviewed_rolling_sole import signed_contracts
    from verify_reviewed_visual_root import signed_root_contract
    expected=signed_contracts(project);root,_=signed_root_contract(project,expected)
    if expected[0]["move_sha256"]!=a.move_sha256 or root is None:
        raise ValueError("missing exact reviewed fullrun signed root/sole contract")
    before=inventory(project.parent)
    if len(before)!=58:raise ValueError("expected exact approved private 58-file diagnostic closure")
    out.mkdir();xdg=out/"xdg";xdg.mkdir(mode=0o700)
    print(f"Private fullrun actual evidence: {out}",flush=True)
    env={k:v for k,v in os.environ.items() if not k.startswith(("FATE_NATIVE_SMOKE_","FATE_NATIVE_QA_")) and k!="FATE_NATIVE_FRAME_COST_TRACE"}
    env.pop("DISPLAY",None);env.pop("WAYLAND_DISPLAY",None)
    env.update(XDG_RUNTIME_DIR=str(xdg),FATE_NATIVE_RENDERER="vulkan",LP_NUM_THREADS="1",FATE_NATIVE_SMOKE_GAIT_PHASE="1",
               FATE_NATIVE_SMOKE_SOLE_TRACE="1",FATE_NATIVE_SMOKE_SOLE_MATERIAL="Fate_BaseBody_Neutral",
               FATE_NATIVE_SMOKE_STREET_CAMERA="orbit-wide",FATE_NATIVE_SMOKE_STREET_POSE_CAPTURE=str(out/"captures"),
               FATE_NATIVE_SMOKE_STEREO_CAPTURE="1",FATE_NATIVE_QA_REVIEWED_SOLE_TRACE="1",
               FATE_NATIVE_QA_PRESENTED_BODY=str(out/"presented-body"))
    if a.original_hand_audit:env["FATE_NATIVE_QA_ORIGINAL_HAND_GARMENT"]="1"
    log=out/"runtime.log"
    runs={"native":run([str(editor),"--smoke-project-headless",str(project)],log,env,editor.parent,600)}
    # Preserve exact native execution identity even on structural or
    # measured failure. Relative baseline probe consumes this receipt.
    unchanged=before==inventory(project.parent)
    # Retain actual partial coverage/measurements even if native fails
    # before completion; no threshold acceptance from a partial trace.
    raw_lines=log.read_text(errors="replace").splitlines()
    tags=("ReviewedSoleContract","ReviewedSolePivot","ReviewedSoleTraceSummary","ReviewedVisualRootContract",
          "ReviewedVisualRootPose","StreetJoltCloth","StreetGarmentContact","StreetCamera",
          "StreetPoseCapture","StereoPoseCapture","OriginalHandGarmentContact")
    observed={k:sum(line.startswith(k+",") for line in raw_lines) for k in tags}
    observed_cloth=[]
    for line in raw_lines:
        if not line.startswith("StreetJoltCloth,"):continue
        try:r=list(map(float,line.split(",")[1:]))
        except ValueError:continue
        if len(r)==10 and all(math.isfinite(x) for x in r):observed_cloth.append(r)
    partial={"actual_row_counts":observed,"actual_last_finite_cloth_tick":None,
             "observed_only_not_acceptance":True, "original_hand":observed_original_hand(raw_lines)}
    if observed_cloth:
        partial.update(actual_last_finite_cloth_tick=observed_cloth[-1][1],observed_pin_error_max=max(r[3]for r in observed_cloth),
                       observed_cage_strain_max=max(r[5]for r in observed_cloth),observed_mapped_strain_max=max(r[7]for r in observed_cloth),
                       observed_capsule_clearance_min=min(r[6]for r in observed_cloth),observed_retry_max=max(r[8]for r in observed_cloth))
    native={"native_exit":runs["native"]["exit"],"input_file_count":len(before),"inputs_unchanged":unchanged,
            "editor_sha256":digest(editor),"kernel_sha256":digest(kernel),"project_sha256":digest(project),
            "actual_runtime_log_sha256":digest(log)}
    (out/"native-execution.json").write_text(json.dumps(native,indent=2)+"\n")
    commands={
      "sole":([sys.executable,"-B",str(audit_dir/"verify_reviewed_rolling_sole.py"),str(project),str(log),str(out/"sole.json")],out/"sole.json"),
      "root_absolute":([sys.executable,"-B",str(audit_dir/"verify_reviewed_visual_root.py"),str(project),str(log),str(out/"root-absolute.json")],out/"root-absolute.json"),
      "orbit_cloth_hand":([sys.executable,"-B",str(audit_dir/"verify_reviewed_fullrun_orbit.py"),str(project),str(log),str(out/"captures"),str(out/"orbit-cloth-hand.json")],out/"orbit-cloth-hand.json"),
    }
    snap=out/"presented-body"/"snapshot.json"
    if snap.is_file():
        commands["final_body"]=([str(blender),"-b","--factory-startup","-noaudio","-t","1","--python-exit-code","2","--python",
                                 str(audit_dir/"audit_native_skin_pose.py"),"--","--presented",str(snap),str(out/"final-body.json")],out/"final-body.json")
    # Independently link the actual final body capture to the same
    # published root/parent renderer matrices and logical revision in each
    # root/sole frame. This prevents a different-pose body proof being used.
    body_same_pose=None
    if snap.is_file():
        try:
            d=json.loads(snap.read_bytes())
            root_rows={};left_rows={}
            for line in log.read_text().splitlines():
                if line.startswith("ReviewedVisualRootPose,"):
                    item=json.loads(line.split(",",1)[1]);root_rows[item["frame"]]=item
                elif line.startswith("ReviewedSolePivot,"):
                    item=json.loads(line.split(",",1)[1])
                    if item["side"]==0:left_rows[item["frame"]]=item
            body_same_pose=(len(root_rows)==len(left_rows)==168 and d["project_sha256"]==a.project_sha256 and
                            d["signed_move_sha256"]==a.move_sha256 and all(
                q["published_pose_matrices"][root["root_node"]]==root_rows[q["logical_frame"]]["root_pose"] and
                q["published_pose_matrices"][root["parent_node"]]==root_rows[q["logical_frame"]]["parent_pose"] and
                q["pose_revision"]==root_rows[q["logical_frame"]]["pose_revision"] and
                q["live_motion_state"]==left_rows[q["logical_frame"]]["motion_state"] and
                q["grounded"]==left_rows[q["logical_frame"]]["grounded"] for q in d["samples"]))
        except (ValueError,KeyError,IndexError):body_same_pose=False
    receipts={}
    for key,(cmd,receipt) in commands.items():
        runs[key]=run(cmd,out/(key+".log"),env,editor.parent,300)
        if receipt.is_file():
            data=json.loads(receipt.read_bytes())
            # Bind independent result to the actual source/run/snapshot
            # rather than trusting an unrelated positive JSON.
            if key=="final_body":
                if data["signed_project_sha256"]!=a.project_sha256 or data["signed_move_sha256"]!=a.move_sha256 or data["actual_snapshot_sha256"]!=digest(snap):
                    raise ValueError("final actual presented body receipt source mismatch")
            elif data["actual_project_sha256"]!=a.project_sha256 or data["actual_move_sha256"]!=a.move_sha256 or data["actual_runtime_log_sha256"]!=digest(log):
                raise ValueError("independent actual fullrun receipt source mismatch")
            receipts[key]={"sha256":digest(receipt),"data":data}
    unchanged=unchanged and before==inventory(project.parent) and digest(editor)==a.editor_sha256 and digest(kernel)==a.kernel_sha256
    body=receipts.get("final_body",{}).get("data",{});orbit=receipts.get("orbit_cloth_hand",{}).get("data",{})
    sole=receipts.get("sole",{}).get("data",{});root=receipts.get("root_absolute",{}).get("data",{})
    result={"schema":"fate.native.reviewed-fullrun-technical-diagnostic.v1","native_execution":native,
            "source_inputs_unchanged":unchanged,"partial_observations":partial,"runs":runs,"receipt_sha256":{k:v["sha256"]for k,v in receipts.items()},
            "actual_reviewed_sole_pass":sole.get("reviewed_rolling_contact_pass"),
            "actual_absolute_visual_root_pass":root.get("reviewed_visual_root_pass"),
            "actual_same_candidate_baseline_relative_root_pass":None,"actual_cloth_pass":orbit.get("cloth",{}).get("existing_cloth_contact_limits_pass"),
            "actual_orbit_stereo_pass":orbit.get("orbit",{}).get("actual_vulkan_orbit_stereo_pass"),
            "actual_original_hand_contact_pass":orbit.get("hand",{}).get("hand_contact_pass"),
            "actual_final_body_pass":body.get("whole_body_diagnostic",{}).get("absolute_defect_free"),
            "actual_final_body_root_same_pose":body_same_pose,
            "technical_acceptance_complete":False,"motion_admitted":False,"artist_approved":False}
    (out/"technical-diagnostic.json").write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps(result,indent=2))
    # No false overall PASS. A separate same-candidate baseline-relative
    # proof and complete actual original hand gate are mandatory.
    return 1 if unchanged and native["native_exit"]==0 else 2


if __name__=="__main__":sys.exit(main())
