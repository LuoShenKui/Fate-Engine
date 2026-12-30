#!/usr/bin/env python3
"""Separate actual signed same-clip Ozz baseline-relative visual-root gate.

The existing absolute signed-bind gate remains unchanged and its prior
measured result must agree with an independent replay. A relative result
does not override the absolute result or the original rolling sole gate.
"""
import argparse
import copy
import json
from pathlib import Path
import subprocess

import verify_reviewed_rolling_sole as sole
import verify_reviewed_visual_root as visual

require=sole.require
TOL=visual.TOL
BASIS_INDICES=(0,1,2,4,5,6,8,9,10)


def exact_file(path,expected):
    require(sole.valid_digest(expected) and sole.digest_file(path)==expected,
            "exact supplied evidence digest mismatch: "+path.name)
    return path.read_bytes()


def inventory(root):
    paths={}
    for p in root.rglob("*"):
        require(not p.is_symlink(),"baseline/variant source tree contains symlink")
        if p.is_file():paths[str(p.relative_to(root))]=sole.digest_file(p)
    return paths


def same_clip_sources(old,variant):
    old_sole=sole.signed_contracts(old);new_sole=sole.signed_contracts(variant)
    baseline=sole.strict_json(old.read_bytes());changed=sole.strict_json(variant.read_bytes())
    a=baseline["character"]["locomotion"];b=changed["character"]["locomotion"]
    require("reviewed_move_visual_root_x_curve" not in a and "reviewed_move_visual_root_x_curve" in b,
            "baseline must be exact no-X original; variant explicitly X")
    stripped=copy.deepcopy(changed);c=stripped["character"]["locomotion"]
    c.pop("reviewed_move_visual_root_x_curve")
    if "move_visual_root_y_curve" in a:c["move_visual_root_y_curve"]=a["move_visual_root_y_curve"]
    else:c.pop("move_visual_root_y_curve",None)
    require(stripped==baseline,"same-clip diagnostic descriptor changed outside X/Y")
    for side in (0,1):
        require(all(old_sole[side][k]==new_sole[side][k] for k in
                    ("character_sha256","material_sha256","move_sha256","window","contact_pivot","ankle_name","ankle_node")),
                "baseline/new signed assets or support contracts differ")
    expected,offset=visual.signed_root_contract(variant,new_sole)
    require(expected is not None and expected["root_bind_model"]==visual.IDENTITY and
            expected["parent_bind_model"]==visual.IDENTITY,"reviewed baseline probe requires exact original identity bind")
    # This explicit independent old three-clip oracle applies only to this
    # reviewed original no-turn/no-sprint family, not arbitrary animation
    # with animated root or ancestor tracks.
    require(not any(k in a for k in ("sprint","turn_steps")),"unsupported extra clip/turn source in baseline")
    clip_digests={}
    for name in ("idle","move","air"):
        f=a[name]
        x=sole.local_file(old.parent,f["path"]);y=sole.local_file(variant.parent,b[name]["path"])
        h=sole.digest_file(x)
        require(sole.valid_digest(f["sha256"]) and h==f["sha256"]==sole.digest_file(y)==b[name]["sha256"],
                "actual same signed "+name+" clip bytes differ")
        doc=sole.strict_json(x.read_bytes())
        require(doc["version"]==1 and type(doc["tracks"]) is list,"unsupported signed source motion")
        names=[t["node"] for t in doc["tracks"]]
        require(len(names)==len(set(names)) and not set(names)&{"Fate_Root","Fate_HeadRig_v01"},
                "root/parent source is explicitly animated; constant missing-track baseline invalid")
        clip_digests[name]=h
    # The scope is the exact original top-level armature parent, not a
    # hierarchy with unreviewed animated ancestor transforms.
    actor=changed["character"]
    man=sole.local_file(variant.parent,actor["asset_manifest"])
    model=sole.local_file(man.parent,sole.strict_json(man.read_bytes())["runtime"]["entry"])
    nodes=visual.glb_nodes(model)
    require(not any(expected["parent_node"] in n.get("children",[]) for n in nodes),"unsupported root armature ancestor")
    return old_sole,new_sole,expected,offset,clip_digests


def basis_matrix(raw,bind):
    basis=sole.vector(raw,9);out=list(bind)
    for i,x in zip(BASIS_INDICES,basis):out[i]=x
    return sole.affine_matrix(out)


def validate_probe(probe,old_sole,expected,log_sha):
    require(probe["schema"]=="fate.native.reviewed-visual-root-baseline-probe.v1" and
            probe["old_project_sha256"]==old_sole[0]["project_sha256"] and
            probe["xy_project_sha256"]==expected["project_sha256"] and
            probe["actual_trace_sha256"]==log_sha and probe["runtime_sha256"]==expected["character_sha256"] and
            probe["root_node"]==expected["root_node"] and probe["parent_node"]==expected["parent_node"],
            "decoded baseline receipt not tied to exact signed projects/trace/rig")
    require(probe["old_standalone_clip_samples"]==99 and probe["old_and_XY_locomotion_samples_each"]==200 and
            probe["actual_rendered_root_rows"]==168 and probe["signed_bind_identity_exact"] is True and
            probe["independent_baseline_relative_basis_pass"] is True and probe["motion_admitted"] is False,
            "missing independent native decoded baseline coverage")
    for key in ("old_standalone_relative_basis_max_error","old_locomotion_relative_basis_max_error","xy_locomotion_relative_basis_max_error",
                "actual_trace_relative_basis_max_error","old_XY_translation_error_max_m"):
        require(sole.number(probe[key]) and 0<=probe[key]<=TOL,"decoded baseline failed unchanged comparison: "+key)
    require(probe["old_vs_XY_basis_difference_max"]==0,"actual decoded old vs X/Y basis changed")
    r=basis_matrix(probe["independent_decoded_root_basis"],expected["root_bind_model"])
    p=basis_matrix(probe["independent_decoded_parent_basis"],expected["parent_bind_model"])
    # Record independent actual decoded matrices, never use raw trace to
    # construct them. The source bind matrices remain independently checked.
    for k,ref in (("root",r),("parent",p)):
        absolute=max(abs(ref[i]-expected[k+"_bind_model"][i]) for i in BASIS_INDICES)
        require(abs(probe["decoded_"+k+"_absolute_basis_max_error"]-absolute)<=TOL,
                "inconsistent decoded absolute basis receipt")
    reference=copy.deepcopy(expected);reference["root_bind_model"]=r;reference["parent_bind_model"]=p
    return reference


def verify_trace(variant,log,expected_sole,expected,offset,reference,absolute_receipt,sole_receipt):
    lines=log.read_text().splitlines()
    require(any("Doorless project smoke: 168 runtime frames" in l for l in lines) and
            "Fate Native Room GPU bootstrap exited cleanly." in lines,"actual complete native runtime not verified")
    actual_sole,sole_rows=sole.parse_log(lines)
    require(all(set(actual_sole[s])==set(expected_sole[s])|{"schema","actor","landmark_vertices"} and
                sole.equivalent_signed_json({k:actual_sole[s][k] for k in expected_sole[s]},expected_sole[s]) for s in (0,1)),
            "actual reviewed sole signature differs from exact signed source")
    actual,rows=visual.parse_root(lines,True)
    visual.match_root_contract(actual,expected)
    log_sha=sole.digest_file(log)
    for prior in (absolute_receipt,sole_receipt):
        require(prior["actual_project_sha256"]==sole.digest_file(variant) and prior["actual_runtime_log_sha256"]==log_sha and
                prior["actual_character_sha256"]==expected["character_sha256"] and prior["actual_move_sha256"]==expected["move_sha256"] and
                prior["artist_approved"] is False,"prior absolute or sole receipt mismatch")
    # Re-evaluate both independent prior results without modification.
    absolute=visual.evaluate(expected,offset,rows,sole_rows)
    contact=sole.evaluate(expected_sole,sole_rows)
    require(absolute_receipt["schema"]=="fate.native.reviewed-visual-root-receipt.v1" and
            all(absolute_receipt[k]==v for k,v in absolute.items()),"prior absolute signed-bind failure/result did not replay exactly")
    require(sole_receipt["schema"]=="fate.native.reviewed-rolling-sole-receipt.v1" and
            all(sole_receipt[k]==v for k,v in contact.items()),"prior strict rolling sole result did not replay exactly")
    relative=visual.evaluate(reference,offset,rows,sole_rows)
    basis_delta=max(abs(row[k+"_pose"][i]-reference[k+"_bind_model"][i]) for row in rows for k in ("root","parent") for i in BASIS_INDICES)
    return absolute,contact,relative,basis_delta


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("baseline_project","variant_project","log","probe","probe_receipt","absolute_receipt","sole_receipt",
                 "native_execution_receipt","editor","receipt"):
        p.add_argument(name,type=Path)
    for name in ("probe","probe-receipt","absolute-receipt","sole-receipt","native-execution-receipt","editor","kernel"):
        p.add_argument("--"+name+"-sha256",required=True)
    a=p.parse_args()
    require(not a.receipt.exists(),"relative receipt path must be new")
    old=a.baseline_project.resolve(strict=True);variant=a.variant_project.resolve(strict=True);log=a.log.resolve(strict=True)
    editor=a.editor.resolve(strict=True);probe=a.probe.resolve(strict=True)
    execution=sole.strict_json(exact_file(a.native_execution_receipt,a.native_execution_receipt_sha256))
    # Native execution receipt is independently supplied from the actual
    # editor run, not from a probe or the raw trace itself.
    require(execution["native_exit"]==0 and execution["inputs_unchanged"] is True and
            execution["project_sha256"]==sole.digest_file(variant) and execution["actual_runtime_log_sha256"]==sole.digest_file(log),
            "missing exact actual native execution identity")
    require(execution["editor_sha256"]==a.editor_sha256 and execution["kernel_sha256"]==a.kernel_sha256,
            "actual native execution binary provenance differs")
    exact_file(editor,a.editor_sha256);exact_file(editor.parent/"fate_world_kernel",a.kernel_sha256)
    exact_file(probe,a.probe_sha256)
    expected_probe=exact_file(a.probe_receipt,a.probe_receipt_sha256)
    old_sole,new_sole,expected,offset,clips=same_clip_sources(old,variant)
    baseline_files=inventory(old.parent);variant_files=inventory(variant.parent)
    require(all(variant_files.get(k)==v for k,v in baseline_files.items()),"old baseline clone files differ in X/Y variant")
    # Execute the actual independent native Ozz probe again. Its deterministic
    # JSON must match the pre-captured receipt byte-for-byte. The old/no-X
    # decoded baseline is generated before its own raw-trace comparison.
    replay=subprocess.run([str(probe),str(old),str(variant),str(log)],check=False,capture_output=True,timeout=90)
    require(replay.returncode==0 and replay.stdout==expected_probe and not replay.stderr,
            "actual independent native decoded baseline probe replay differs")
    exact_file(probe,a.probe_sha256)
    native_probe=sole.strict_json(replay.stdout)
    reference=validate_probe(native_probe,old_sole,expected,sole.digest_file(log))
    absolute_receipt=sole.strict_json(exact_file(a.absolute_receipt,a.absolute_receipt_sha256))
    contact_receipt=sole.strict_json(exact_file(a.sole_receipt,a.sole_receipt_sha256))
    absolute,contact,relative,basis_delta=verify_trace(variant,log,new_sole,expected,offset,reference,absolute_receipt,contact_receipt)
    require(sole.digest_file(old)==old_sole[0]["project_sha256"] and sole.digest_file(variant)==expected["project_sha256"] and
            baseline_files==inventory(old.parent) and variant_files==inventory(variant.parent),
            "signed source closure changed during independent probe")
    result={"schema":"fate.native.reviewed-visual-root-relative-receipt.v1","comparison":"exact signed same-clip independently decoded Ozz basis; original absolute-bind/sole gates remain separate",
            "actual_project_sha256":expected["project_sha256"],"baseline_project_sha256":old_sole[0]["project_sha256"],
            "actual_character_sha256":expected["character_sha256"],"actual_runtime_log_sha256":sole.digest_file(log),
            "signed_clip_sha256":clips,"native_execution_receipt_sha256":a.native_execution_receipt_sha256,
            "editor_sha256":a.editor_sha256,"kernel_sha256":a.kernel_sha256,"baseline_probe_sha256":a.probe_sha256,
            "baseline_probe_receipt_sha256":a.probe_receipt_sha256,"baseline_probe_replay_byte_exact":True,
            "baseline_source_files_preserved":len(baseline_files),"variant_source_files_preserved":len(variant_files),
            "unchanged_absolute_receipt_sha256":a.absolute_receipt_sha256,"unchanged_sole_receipt_sha256":a.sole_receipt_sha256,
            "absolute_signed_bind_visual_root_pass":absolute["reviewed_visual_root_pass"],
            "absolute_signed_bind_failure_count":len(absolute["failures"]),
            "baseline_relative_visual_root_pass":relative["reviewed_visual_root_pass"],
            "baseline_relative_basis_max_error":basis_delta,"baseline_relative_maximum_errors":relative["maximum_errors"],
            "baseline_relative_failures":relative["failures"],"strict_rolling_contact_pass":contact["reviewed_rolling_contact_pass"],
            "strict_rolling_vertical_error_max_m":{k:s["vertical_error_max_m"] for k,s in contact["sides"].items()},
            "motion_admitted":False,"artist_approved":False}
    with a.receipt.open("x") as f:json.dump(result,f,indent=2);f.write("\n")
    print(json.dumps(result,indent=2))
    require(relative["reviewed_visual_root_pass"],"actual relative decoded-basis visual root rejected")
    # Relative root success alone never implies combined contact success.
    # Original absolute and contact outcomes remain separately visible.


if __name__=="__main__":main()
