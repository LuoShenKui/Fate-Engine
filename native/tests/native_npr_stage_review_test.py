#!/usr/bin/env python3
"""Opt-in native Vulkan isolated stage A/B/A receipt and immutable input gate."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import tempfile

STAGES=("eye-detail","hair-detail","face-detail","face-layer-reveal","actor-outline",
        "authored-camera-morph","independent-actor-key","independent-face-key")
ANGLES=(0,45,180)
DIM=(640,480)


def sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f,"sha256").hexdigest()


def snapshot(root):
    result={}
    for p in root.rglob("*"):
        assert not p.is_symlink(),p
        if p.is_file():result[p.relative_to(root).as_posix()]=sha(p)
    return result


def verify(out):
    report=json.loads((out/"npr-stage-review.json").read_text())
    assert report["schema"]=="fate.native.npr-stage-review.v1"
    assert report["capture_mode"]=="primary_head_stage_ab_a" and report["result"]=="completed"
    assert report["renderer"]=="Vulkan offscreen" and not report["project_modified"] and not report["visual_accepted"]
    pose=report["pose"];frame=report["framing"];fidelity=report["fidelity"]
    assert pose["kind"]=="bind" and pose["expression"]=="neutral" and pose["matrix_count"]>0
    assert not pose["animation_advanced"] and not pose["physics_advanced"]
    assert len(pose["matrices_sha256"])==64
    assert fidelity["viewport_samples"]==1 and len(fidelity["preset_sha256"])==len(fidelity["ramp_sha256"])==64
    assert tuple(frame["resolution"])==DIM and frame["crop"]=="none"
    files=set()
    def image(meta):
        name=meta["file"];assert name not in files and Path(name).name==name
        files.add(name);path=out/name;assert not path.is_symlink()
        assert sha(path)==meta["sha256"] and len(meta["linear_rgba_sha256"])==64
        header=path.read_bytes()[:24]
        assert header[:8]==b"\x89PNG\r\n\x1a\n" and struct.unpack(">II",header[16:24])==DIM
    assert tuple(v["azimuth_degrees"] for v in report["views"])==ANGLES
    active=observed=0
    observed_ids=set();inactive_ids=set();configured_rows=[]
    for v in report["views"]:
        assert v["pose_matrices_sha256"]==pose["matrices_sha256"] and v["camera_target"]==frame["camera_target"]
        angle=math.radians(v["azimuth_degrees"]);p=frame["camera_target"];r=frame["horizontal_radius_m"]
        want=(p[0]+r*math.sin(angle),p[1]+frame["eye_offset_y_m"],p[2]+(-1 if frame["faces_negative_z"] else 1)*r*math.cos(angle))
        assert all(math.isclose(a,b,abs_tol=2e-5) for a,b in zip(v["camera_eye"],want))
        baseline=v["baseline"];image(baseline)
        shadow=v["shadow_state"]
        assert set(shadow)=={"static_builds","actor_builds","static_active","actor_active"}
        assert shadow["static_builds"]>=0 and shadow["actor_builds"]>=0
        assert tuple(s["id"] for s in v["stages"])==STAGES
        configured_rows.append(tuple(s["configured"] for s in v["stages"]))
        for s in v["stages"]:
            if not s["configured"]:
                assert s["status"]=="inactive" and "disabled" not in s and "restored" not in s
                inactive_ids.add(s["id"]);continue
            active+=1
            image(s["disabled"]);image(s["restored"])
            assert s["baseline_replay_exact"] and s["scene_outline_state_retained"] and s["scene_shadow_cache_state_retained"]
            for k in ("sha256","linear_rgba_sha256"):assert s["restored"][k]==baseline[k]
            rgb=s["changed_rgb_pixels"];alpha=s["changed_alpha_pixels"];bounds=s["changed_rgb_bounds_png_inclusive"]
            assert 0<=rgb<=DIM[0]*DIM[1] and 0<=alpha<=DIM[0]*DIM[1]
            assert not s["color_only"] or alpha==0
            if rgb:
                assert len(bounds)==4 and 0<=bounds[0]<=bounds[2]<DIM[0] and 0<=bounds[1]<=bounds[3]<DIM[1]
                assert 0<s["maximum_linear_rgb_delta_8bit"]<=255
            else:assert bounds is None and s["maximum_linear_rgb_delta_8bit"]==0
            changed=rgb or alpha
            assert s["status"]==("observed" if changed else "unobserved")
            assert (s["disabled"]["linear_rgba_sha256"]!=baseline["linear_rgba_sha256"])==bool(changed)
            if changed:observed+=1;observed_ids.add(s["id"])
    assert len(set(configured_rows))==1
    assert report["active_stage_view_cases"]==active and report["observed_stage_view_cases"]==observed
    assert set(p.name for p in out.iterdir())==files|{"npr-stage-review.json"}
    return report,observed_ids,inactive_ids


def run(args,out):
    runtime=args.runtime.resolve(strict=True);project=args.project.resolve(strict=True);out=out.resolve()
    assert not out.exists() and not out.is_relative_to(project.parent)
    before=snapshot(project.parent)
    subprocess.run([runtime,"--capture-npr-stages",project,out],check=True,timeout=300)
    report,observed,inactive=verify(out)
    assert set(args.require_observed)<=observed and set(args.require_inactive)<=inactive
    # Verify signed source identity and selected fidelity file bytes from actual Project closure.
    authored=json.loads(project.read_text());scene_at=project.parent/authored["asset_manifest"]
    scene=json.loads(scene_at.read_text());actor_at=project.parent/authored["character"]["asset_manifest"]
    actor=json.loads(actor_at.read_text())
    assert report["scene_sha256"]==sha(scene_at.parent/scene["runtime"]["entry"])
    assert report["character_sha256"]==sha(actor_at.parent/actor["runtime"]["entry"])
    assert report["recipe_sha256"]==sha(project.parent/authored["recipe"])
    assert report["material_sha256"]==sha(project.parent/authored["character"]["material_profile"]["path"])
    preset_paths=[project.parent/z["path"] for z in authored["fidelity"]["presets"]]
    preset=next(path for path in preset_paths if json.loads(path.read_text())["id"]==report["fidelity"]["id"])
    preset_doc=json.loads(preset.read_text())
    assert report["fidelity"]["preset_sha256"]==sha(preset)
    assert report["fidelity"]["ramp_sha256"]==sha(preset.parent/preset_doc["ramp"])
    repeat=subprocess.run([runtime,"--capture-npr-stages",project,out],capture_output=True,text=True,timeout=45)
    assert repeat.returncode!=0 and "new output directory" in repeat.stderr
    assert verify(out)[0]==report and before==snapshot(project.parent)
    if args.negative_project:
        negative=args.negative_project.resolve(strict=True)
        assert not out.is_relative_to(negative.parent)
        prior=snapshot(negative.parent)
        with tempfile.TemporaryDirectory(prefix="fate-stage-negative-") as d:
            refused=Path(d)/"must-not-exist"
            denial=subprocess.run([runtime,"--capture-npr-stages",negative,refused],capture_output=True,text=True,timeout=45)
            assert denial.returncode!=0 and "selected 1x Fidelity and single primary actor" in denial.stderr
            assert not refused.exists()
        assert prior==snapshot(negative.parent)
    print("Actual native NPR stages completed;",report["active_stage_view_cases"],"active;",
          report["observed_stage_view_cases"],"observed; exact replays and source closure unchanged.",
          "Observed:",sorted(observed),"Inactive:",sorted(inactive))


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("runtime",type=Path);p.add_argument("project",type=Path);p.add_argument("output",type=Path,nargs="?")
    p.add_argument("--require-observed",nargs="*",default=[]);p.add_argument("--require-inactive",nargs="*",default=[])
    p.add_argument("--negative-project",type=Path)
    args=p.parse_args()
    if args.output is not None:run(args,args.output)
    else:
        with tempfile.TemporaryDirectory(prefix="fate-npr-stage-review-") as d:
            run(args,Path(d)/"capture")


if __name__=="__main__":main()
