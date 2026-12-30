#!/usr/bin/env python3
"""Separate exact staged fullrun same-candidate decoded root comparison.

The actual private candidate Ozz oracle samples its independently decoded
no-X counterpart in memory, with no render log input. The old Move's
reference cannot be reused. Original absolute and reviewed sole results
remain explicitly separate, even if the actual candidate fails.
"""
import argparse
import copy
import json
from pathlib import Path
import subprocess

import verify_reviewed_rolling_sole as sole
import verify_reviewed_visual_root as visual
import verify_reviewed_visual_root_relative as relative

require=sole.require
PROJECT="d8b35576453b8bf083f17dec372026dcd234ed4088667c1e542027ba49f874e7"
MOVE="dde578faadef802b79caa4b3878d2efa54e604fcd33ed7dc304195daf89ff6e9"


def exact_candidate_sources(project):
    expected=sole.signed_contracts(project);contract,offset=visual.signed_root_contract(project,expected)
    require(contract is not None and contract["project_sha256"]==PROJECT and contract["move_sha256"]==MOVE and
            contract["root_bind_model"]==visual.IDENTITY and contract["parent_bind_model"]==visual.IDENTITY,
            "exact approved technical fullrun root binding required")
    doc=sole.strict_json(project.read_bytes());actor=doc["character"];loc=actor["locomotion"]
    require(not any(k in loc for k in ("sprint","turn_steps")),"unsupported additional animation source")
    manifest=sole.local_file(project.parent,actor["asset_manifest"])
    model=sole.local_file(manifest.parent,sole.strict_json(manifest.read_bytes())["runtime"]["entry"])
    nodes=visual.glb_nodes(model)
    require(not any(contract["parent_node"] in n.get("children",[]) for n in nodes),"unsupported root armature ancestor")
    clips=[]
    for name in ("idle","move","air"):
        ref=loc[name];f=sole.local_file(project.parent,ref["path"]);h=sole.digest_file(f)
        require(sole.valid_digest(ref["sha256"]) and h==ref["sha256"],"exact signed candidate "+name+" source mismatch")
        raw=sole.strict_json(f.read_bytes());require(raw["version"]==1 and type(raw["tracks"]) is list,"unsupported candidate motion source")
        names=[t["node"]for t in raw["tracks"]];require(len(names)==len(set(names)) and "Fate_HeadRig_v01" not in names,"candidate parent explicitly animated or duplicated track")
        root=[t for t in raw["tracks"]if t["node"]=="Fate_Root"]
        if name=="move":
            require(len(root)==1 and set(root[0])=={"node","rotation_xyzw"},"candidate explicit identity root track required")
            keys=root[0]["rotation_xyzw"]
            require(len(keys)==17,"candidate explicit root requires exact17 keys")
            duration=raw["duration_seconds"]
            for i,k in enumerate(keys):
                sole.vector(k,5)
                require(abs(k[0]-duration*i/16)<=1e-7 and k[1:]==[0,0,0,1],
                        "candidate contains nonidentity root or nonuniform root key")
        else:require(not root,"candidate Idle/Air root must remain source bind")
        clips.append(h)
    return expected,contract,offset,clips


def validate_candidate_probe(probe,contract,clips):
    require(probe["schema"]=="fate.native.fullrun-same-clip-visual-root-baseline.v1" and
            probe["project_sha256"]==contract["project_sha256"] and probe["runtime_sha256"]==contract["character_sha256"] and
            probe["clip_sha256"]==clips and probe["root_node"]==contract["root_node"] and probe["parent_node"]==contract["parent_node"],
            "candidate oracle does not bind exact new clips/rig")
    require(probe["explicit_candidate_identity_root_keys"]==17 and probe["standalone_samples"]==99 and
            probe["same_candidate_nox_and_xy_samples_each"]==200 and probe["signed_bind_identity_exact"] is True and
            probe["independent_candidate_baseline_pass"] is True and probe["motion_admitted"] is False and probe["artist_approved"] is False,
            "candidate independent native baseline coverage invalid")
    for k in ("standalone_relative_basis_max_error","nox_relative_basis_max_error","xy_relative_basis_max_error","translation_error_max_m"):
        require(sole.number(probe[k]) and 0<=probe[k]<=visual.TOL,"candidate decoded same-clip oracle failed")
    require(probe["nox_vs_xy_basis_difference_max"]==0,"candidate X/Y changed actual decoded basis")
    reference=copy.deepcopy(contract)
    for key in ("root","parent"):
        m=relative.basis_matrix(probe["independent_decoded_"+key+"_basis"],contract[key+"_bind_model"])
        abs_error=max(abs(m[i]-contract[key+"_bind_model"][i])for i in relative.BASIS_INDICES)
        require(abs(probe["decoded_"+key+"_absolute_basis_max_error"]-abs_error)<=visual.TOL,
                "candidate decoded absolute basis measurement differs")
        reference[key+"_bind_model"]=m
    return reference


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for k in ("project","log","probe","probe_receipt","native_execution_receipt","editor","receipt"):
        p.add_argument(k,type=Path)
    p.add_argument("--absolute-receipt",type=Path);p.add_argument("--sole-receipt",type=Path)
    for k in ("probe","probe-receipt","native-execution-receipt","editor","kernel"):
        p.add_argument("--"+k+"-sha256",required=True)
    a=p.parse_args();require(not a.receipt.exists(),"fresh receipt required")
    project=a.project.resolve(strict=True);probe=a.probe.resolve(strict=True);editor=a.editor.resolve(strict=True)
    expected,contract,offset,clips=exact_candidate_sources(project);before=relative.inventory(project.parent)
    execution=sole.strict_json(relative.exact_file(a.native_execution_receipt,a.native_execution_receipt_sha256))
    log_sha=sole.digest_file(a.log)
    require(execution["native_exit"]==0 and execution["inputs_unchanged"] is True and
            execution["project_sha256"]==contract["project_sha256"] and execution["actual_runtime_log_sha256"]==log_sha and
            execution["editor_sha256"]==a.editor_sha256 and execution["kernel_sha256"]==a.kernel_sha256,
            "exact actual fullrun native execution identity required")
    relative.exact_file(editor,a.editor_sha256);relative.exact_file(editor.parent/"fate_world_kernel",a.kernel_sha256)
    relative.exact_file(probe,a.probe_sha256);prior=relative.exact_file(a.probe_receipt,a.probe_receipt_sha256)
    # Oracle receives only the exact signed candidate source; it cannot read
    # actual render log and infer the reference basis from the desired answer.
    replay=subprocess.run([str(probe),str(project)],capture_output=True,check=False,timeout=90)
    require(replay.returncode==0 and replay.stdout==prior and not replay.stderr,"candidate native no-X oracle replay differs")
    relative.exact_file(probe,a.probe_sha256)
    reference=validate_candidate_probe(sole.strict_json(replay.stdout),contract,clips)
    lines=a.log.read_text().splitlines()
    require(any("Doorless project smoke: 168 runtime frames" in l for l in lines) and
            "Fate Native Room GPU bootstrap exited cleanly." in lines,"actual fullrun native trace incomplete")
    actual_sole,sole_rows=sole.parse_log(lines)
    require(all(set(actual_sole[s])==set(expected[s])|{"schema","actor","landmark_vertices"} and
                sole.equivalent_signed_json({k:actual_sole[s][k]for k in expected[s]},expected[s])for s in (0,1)),
            "actual candidate signed sole contracts differ")
    actual_root,rows=visual.parse_root(lines,True);visual.match_root_contract(actual_root,contract)
    absolute=visual.evaluate(contract,offset,rows,sole_rows)
    result=visual.evaluate(reference,offset,rows,sole_rows)
    basis_delta=max(abs(row[k+"_pose"][i]-reference[k+"_bind_model"][i])for row in rows for k in ("root","parent")for i in relative.BASIS_INDICES)
    def verify_prior(path,computed,schema):
        if path is None:return None
        d=sole.strict_json(path.read_bytes())
        require(d["schema"]==schema and d["actual_project_sha256"]==contract["project_sha256"] and
                d["actual_runtime_log_sha256"]==log_sha and d["actual_move_sha256"]==MOVE and
                d["actual_character_sha256"]==contract["character_sha256"] and all(d[k]==v for k,v in computed.items()),
                "prior independent absolute/sole receipt does not replay exactly")
        return sole.digest_file(path)
    absolute_sha=verify_prior(a.absolute_receipt,absolute,"fate.native.reviewed-visual-root-receipt.v1")
    contact=None;contact_error=None;sole_sha=None
    try:contact=sole.evaluate(expected,sole_rows)
    except ValueError as e:contact_error=str(e)
    if contact is not None:sole_sha=verify_prior(a.sole_receipt,contact,"fate.native.reviewed-rolling-sole-receipt.v1")
    else:require(a.sole_receipt is None,"unexpected sole receipt for structurally rejected sole")
    require(before==relative.inventory(project.parent),"candidate source inputs changed")
    receipt={"schema":"fate.native.fullrun-candidate-visual-root-relative-receipt.v1","actual_project_sha256":contract["project_sha256"],
             "actual_runtime_log_sha256":log_sha,"actual_character_sha256":contract["character_sha256"],"actual_move_sha256":MOVE,
             "same_candidate_no_X_probe_binary_sha256":a.probe_sha256,"same_candidate_no_X_probe_receipt_sha256":a.probe_receipt_sha256,
             "same_candidate_no_X_probe_replay_byte_exact":True,"signed_clip_sha256":clips,"source_files_preserved":len(before),
             "actual_editor_sha256":a.editor_sha256,"actual_kernel_sha256":a.kernel_sha256,
             "absolute_signed_bind_visual_root_pass":absolute["reviewed_visual_root_pass"],"absolute_signed_bind_failure_count":len(absolute["failures"]),
             "absolute_prior_receipt_sha256":absolute_sha,
             "baseline_relative_visual_root_pass":result["reviewed_visual_root_pass"],"baseline_relative_basis_max_error":basis_delta,
             "baseline_relative_maximum_errors":result["maximum_errors"],"baseline_relative_failures":result["failures"],
             "strict_rolling_contact_pass":contact["reviewed_rolling_contact_pass"] if contact is not None else None,
             "strict_rolling_structural_error":contact_error,"strict_rolling_prior_receipt_sha256":sole_sha,
             "strict_rolling_vertical_error_max_m":{k:s["vertical_error_max_m"]for k,s in contact["sides"].items()}if contact is not None else None,
             "motion_admitted":False,"artist_approved":False}
    with a.receipt.open("x")as f:json.dump(receipt,f,indent=2);f.write("\n")
    print(json.dumps(receipt,indent=2))
    require(result["reviewed_visual_root_pass"],"actual candidate relative root rejected; no animation admission")


if __name__=="__main__":main()
