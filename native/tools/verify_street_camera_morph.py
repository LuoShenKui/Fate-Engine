#!/usr/bin/env python3
"""Compare camera-morph on/off/restored at each native moving-orbit exposure.

The bound and unbound descriptors authored by author_shino_cheek_candidate.py
use the same augmented mesh. Neither project nor rendering settings are edited.
Each run exercises the bundled native headless entry point, not static captures.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import subprocess

from verify_street_camera import measure, rows


def pixels(log, sole, bound):
    samples = [tuple(map(int, line.split(",")[1:])) for line in log.splitlines()
               if line.startswith("StreetCameraMorph,")]
    if (any(len(row) != 4 for row in samples)
            or [row[0] for row in samples] != list(range(24, 120))
            or any(exact != 1 or pose != sole[frame][1] or not 0 <= count <= 640 * 360
                   for frame, pose, count, exact in samples)):
        raise ValueError("Incomplete same-frame on/off/restored capture or a pose mismatch")
    active = [(frame, pose, count) for frame, pose, count, _ in samples if count]
    if bool(active) != bound or (bound and len(active) == len(samples)):
        raise ValueError("Expected localized changes on bound mesh only and a neutral region")
    return {"samples": len(samples), "active_frames": [frame for frame, _, _ in active],
            "active_held_frames": sum(not pose for _, pose, _ in active),
            "active_released_frames": sum(pose for _, pose, _ in active),
            "max_changed_pixels": max((count for _, _, count in active), default=0)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("review_project", type=Path, help="Directory containing bound and unbound project files")
    parser.add_argument("output", type=Path, help="New receipt directory")
    ns = parser.parse_args()
    exe, root, out = (p.resolve() for p in (ns.runtime, ns.review_project, ns.output))
    if root == out or root in out.parents:
        raise ValueError("Evidence must stay outside the project")
    out.mkdir()
    digest = lambda data: hashlib.sha256(data).hexdigest()
    tree = lambda: {str(p.relative_to(root)): digest(p.read_bytes())
                    for p in root.rglob("*") if p.is_file()}
    before = tree()
    descriptors = {"bound": root / "fate.project.json", "unbound": root / "corrective-off.project.json"}
    configs = {mode: json.loads(p.read_bytes()) for mode, p in descriptors.items()}
    for cfg in configs.values():
        char = cfg["character"]
        if char.get("presentation_pose_hz") != 12 or not char.pop("material_profile", None):
            raise ValueError("Expected signed material profiles and the authored 12 Hz character")
    if configs["bound"] != configs["unbound"]:
        raise ValueError("Bound and unbound descriptors differ beyond the material profile")
    env = {k: v for k, v in os.environ.items() if not k.startswith("FATE_NATIVE_SMOKE_")}
    env.update(FATE_NATIVE_RENDERER="vulkan", FATE_NATIVE_SMOKE_SOLE_TRACE="1",
               FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH")
    cases = [(action, lens) for action in ("walk", "sprint") for lens in ("near", "wide")]

    def run(case):
        action, lens = case
        trial_env = dict(env, FATE_NATIVE_SMOKE_STREET_CAMERA=f"orbit-{lens}")
        if action == "sprint":
            trial_env["FATE_NATIVE_SMOKE_STREET_SPRINT"] = "sprint"
        reference = None
        results = {}
        for mode, descriptor in [("baseline", descriptors["bound"]), *descriptors.items()]:
            capture_env = dict(trial_env)
            if mode != "baseline":
                capture_env["FATE_NATIVE_SMOKE_STREET_CAMERA_MORPH"] = mode
            log_path = out / f"{action}-{lens}-{mode}.log"
            with log_path.open("w") as log:
                subprocess.run([exe, "--smoke-project-headless", descriptor], cwd=out, env=capture_env,
                               stdout=log, stderr=subprocess.STDOUT, check=True, timeout=300)
            log = log_path.read_text()
            camera, sole = rows(log, "StreetCamera", 8), rows(log, "Sole", 20)
            if "Doorless project smoke: 168 runtime frames" not in log:
                raise ValueError(f"{case}/{mode}: incomplete native runtime play")
            if mode == "baseline":
                reference = (camera, sole)
                results.update(measure(camera, sole, moving=True, near=lens == "near"), trace_frames=len(camera))
            else:
                if (camera, sole) != reference:
                    raise ValueError(f"{case}/{mode}: A/B readback changed camera, logic or pose")
                results[mode] = pixels(log, sole, mode == "bound")
        return f"{action}-{lens}", results

    with ThreadPoolExecutor(max_workers=2) as pool:
        receipts = dict(pool.map(run, cases))
    if before != tree():
        raise ValueError("Readback mutated project files")
    result = {"runtime_sha256": digest(exe.read_bytes()), "project_files_unchanged": len(before),
              "cases": receipts, "art_acceptance": False}
    (out / "receipt.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    main()
