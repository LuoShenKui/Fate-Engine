#!/usr/bin/env python3
"""Direct native reviewed-sole diagnostic, deliberately not a green CTest.

The exact old Move is NOT a reviewed new run. Structural capture/negative
controls and contact acceptance are separate. Always preserve raw logs and
a classified aggregate receipt, including genuine old-gait discrepancies.
Exit 0 = all structural checks and strict contact passed (not art approval);
exit 1 = complete structurally valid capture but strict physical failure;
exit 2 = structural/native/negative/shipping failure.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time


EXPECTED_BODY="dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9"
EXPECTED_MOVE="82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64"
PREFIXES=("ReviewedSoleContract,","ReviewedSolePivot,","ReviewedSoleTraceSummary,")


def digest(path):
    with path.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()


def inventory(root):
    result={}
    for p in root.rglob("*"):
        if p.is_symlink():raise ValueError("private staged diagnostic contains a symlink")
        if p.is_file():result[str(p.relative_to(root))]=digest(p)
    return result


def log_info(path):
    lines=path.read_text(errors="replace").splitlines()
    return {
        "log_sha256":digest(path),
        "contract_rows":sum(x.startswith(PREFIXES[0]) for x in lines),
        "pivot_rows":sum(x.startswith(PREFIXES[1]) for x in lines),
        "summary_rows":sum(x.startswith(PREFIXES[2]) for x in lines),
        "native_168_complete":any("Doorless project smoke: 168 runtime frames" in x for x in lines),
        "native_clean_exit_line":"Fate Native Room GPU bootstrap exited cleanly." in lines,
        "rejection_lines":[x for x in lines if "Reviewed sole trace setup failed:" in x or
                           "Reviewed sole trace failed:" in x or
                           "Unsupported reviewed WalkSupport contact_pivot v1 contract." in x],
    }


def run(command, path, env, cwd, timeout):
    start=time.monotonic();timed_out=False
    with path.open("xb") as log:
        try:
            result=subprocess.run(command,cwd=cwd,env=env,stdout=log,stderr=subprocess.STDOUT,timeout=timeout)
            rc=result.returncode
        except subprocess.TimeoutExpired:
            rc=None;timed_out=True
        except OSError as exc:
            rc=None;log.write(("\nProcess launch failed: "+str(exc)+"\n").encode())
    return {"returncode":rc,"timed_out":timed_out,"elapsed_seconds":round(time.monotonic()-start,3),**log_info(path)}


def no_trace(result):
    return all(result[k]==0 for k in ("contract_rows","pivot_rows","summary_rows"))


def complete(result):
    return result["returncode"]==0 and result["native_168_complete"] and result["native_clean_exit_line"]


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("editor",type=Path);p.add_argument("player",type=Path)
    p.add_argument("staged_dir",type=Path);p.add_argument("staging_receipt",type=Path)
    p.add_argument("out",type=Path)
    p.add_argument("--editor-sha256",required=True);p.add_argument("--player-sha256",required=True)
    p.add_argument("--kernel-sha256",required=True)
    a=p.parse_args()
    editor=a.editor.resolve(strict=True);player=a.player.resolve(strict=True)
    staged=a.staged_dir.resolve(strict=True);out=a.out.resolve()
    if out.is_relative_to(staged) or out.exists():raise ValueError("new evidence directory outside staged inputs required")
    if editor.parent!=player.parent:raise ValueError("editor/player must use one exact archived runtime directory")
    kernel=editor.parent/"fate_world_kernel"
    binaries={k:digest(v) for k,v in (("editor",editor),("player",player),("kernel",kernel))}
    if binaries!={"editor":a.editor_sha256,"player":a.player_sha256,"kernel":a.kernel_sha256}:
        raise ValueError("archived binary or kernel SHA mismatch")
    receipt=json.loads(a.staging_receipt.read_bytes())
    if receipt.get("schema")!="fate.reviewed-sole-old-move-diagnostic.v1" or receipt.get("body_sha256")!=EXPECTED_BODY or receipt.get("move_sha256")!=EXPECTED_MOVE or receipt.get("motion_admitted") is not False:
        raise ValueError("wrong exact diagnostic staging receipt")
    legacy=staged/"cooked.project.json"
    good=staged/"old-move-reviewed-sole.diagnostic.project.json"
    stale=staged/"old-move-reviewed-sole.stale-move-negative.project.json"
    if [digest(x) for x in (legacy,good,stale)]!=[receipt["source_project_sha256"],receipt["diagnostic_project_sha256"],receipt["stale_move_negative_sha256"]]:
        raise ValueError("staged descriptor differs from independently recorded receipt")
    before=inventory(staged)
    if len(before)!=receipt["unchanged_source_files"]+2:raise ValueError("unexpected staged diagnostic inventory")
    out.mkdir(parents=False)
    print(f"Private raw diagnostic evidence: {out}",flush=True)
    # Retain OS/driver environment but remove every ambient Fate QA/smoke
    # option so no hidden probe alters the 168-frame source schedule.
    env={k:v for k,v in os.environ.items() if not k.startswith(("FATE_NATIVE_SMOKE_","FATE_NATIVE_QA_")) and k!="FATE_NATIVE_FRAME_COST_TRACE"}
    env.update(FATE_NATIVE_RENDERER="vulkan",LP_NUM_THREADS="1",FATE_NATIVE_SMOKE_SOLE_TRACE="1",
               FATE_NATIVE_SMOKE_SOLE_MATERIAL="Fate_BaseBody_Neutral",
               FATE_NATIVE_SMOKE_STREET_CAMERA="orbit-near",FATE_NATIVE_QA_REVIEWED_SOLE_TRACE="1")
    def native(executable, project, name, timeout):
        return run([str(executable),"--smoke-project-headless",str(project)],out/name,env,executable.parent,timeout)
    results={}
    results["legacy_negative"]=native(editor,legacy,"legacy-negative.log",90)
    results["stale_move_negative"]=native(editor,stale,"stale-move-negative.log",90)
    legacy_result=results["legacy_negative"];stale_result=results["stale_move_negative"]
    legacy_ok=(legacy_result["returncode"] not in (None,0) and no_trace(legacy_result) and
               any("both reviewed contact contracts required" in x for x in legacy_result["rejection_lines"]))
    stale_ok=(stale_result["returncode"] not in (None,0) and no_trace(stale_result) and
              any("Unsupported reviewed WalkSupport contact_pivot v1 contract." in x for x in stale_result["rejection_lines"]))
    results["reviewed_editor"]=native(editor,good,"reviewed-editor.log",420)
    actual=results["reviewed_editor"]
    trace_complete=complete(actual) and [actual[k] for k in ("contract_rows","pivot_rows","summary_rows")]==[2,336,1]
    # Run independent verifier even for an incomplete runtime, preserving its
    # exact diagnostic. Never invent measured contact from a partial capture.
    verifier=Path(__file__).resolve().parents[1]/"authoring/character/verify_reviewed_rolling_sole.py"
    contact=out/"strict-contact-receipt.json"
    results["independent_verifier"]=run([sys.executable,"-B",str(verifier),str(good),str(out/"reviewed-editor.log"),str(contact)],
                                        out/"independent-verifier.log",env,editor.parent,120)
    check=results["independent_verifier"]
    contact_result=None;contact_structural=False;contact_pass=False
    if contact.is_file():
        contact_result=json.loads(contact.read_bytes())
        contact_pass=contact_result.get("reviewed_rolling_contact_pass") is True
        # Receipt is written only after complete wire/signature/pose/ground
        # validation, even when the strict measured error budget fails.
        contact_structural=(trace_complete and
            contact_result.get("schema")=="fate.native.reviewed-rolling-sole-receipt.v1" and
            contact_result.get("actual_project_sha256")==digest(good) and
            contact_result.get("actual_character_sha256")==EXPECTED_BODY and
            contact_result.get("actual_move_sha256")==EXPECTED_MOVE and
            contact_result.get("actual_runtime_log_sha256")==actual["log_sha256"] and
            contact_result.get("frames")==168 and contact_result.get("artist_approved") is False and
            type(contact_result.get("reviewed_rolling_contact_pass")) is bool and
            (check["returncode"]==0 if contact_pass else check["returncode"] not in (None,0)))
    results["shipping_player"]=native(player,good,"shipping-player.log",420)
    ship=results["shipping_player"]
    shipping_ok=complete(ship) and no_trace(ship)
    inputs_unchanged=(before==inventory(staged) and binaries=={k:digest(v) for k,v in (("editor",editor),("player",player),("kernel",kernel))})
    structural=legacy_ok and stale_ok and shipping_ok and trace_complete and contact_structural and inputs_unchanged
    conclusion=("complete_strict_contact_pass" if contact_pass else "complete_strict_contact_rejected") if structural else "structural_or_native_rejected"
    result={"schema":"fate.native.reviewed-sole-old-move-execution.v1","binary_sha256":binaries,
            "fixture_project_sha256":digest(good),"staging_receipt_sha256":digest(a.staging_receipt),
            "actual_native_trace_complete":trace_complete,"independent_trace_valid":contact_structural,
            "legacy_refused_without_trace":legacy_ok,"stale_move_refused_without_trace":stale_ok,
            "shipping_ignored_qa_flag_without_trace":shipping_ok,"inputs_unchanged":inputs_unchanged,
            "structural_diagnostic_pass":structural,"strict_contact_pass":contact_pass if contact_structural else None,
            "strict_contact_receipt_sha256":digest(contact) if contact.is_file() else None,
            "conclusion":conclusion,"motion_admitted":False,"artist_approved":False,"runs":results}
    if contact_structural:
        result["contact_metrics_m"]={side:{k:contact_result["sides"][side][k] for k in
            ("active_frames","core_pairs","edge_pairs","core_slip_max_m","edge_slip_max_m","vertical_error_max_m","raw_adjacent_max_m","migration_max_m")}
            for side in ("left","right")}
    (out/"execution-receipt.json").write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps(result,indent=2))
    return (0 if contact_pass else 1) if structural else 2


if __name__=="__main__":sys.exit(main())
