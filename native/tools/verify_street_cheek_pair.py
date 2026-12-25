#!/usr/bin/env python3
"""Verify two signed camera morphs on one Shino mesh in the original street."""
import argparse
import csv
from concurrent.futures import ThreadPoolExecutor
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import subprocess

from verify_street_camera import measure, rows
from verify_street_camera_morph import pixels


def pixel_hashes(log):
    observed = [r[1:] for r in csv.reader(log.splitlines())
                if r and r[0] == "StreetCameraMorphPixels"]
    if ([int(r[0]) for r in observed] != list(range(24, 120))
            or any(len(r) != 3 or not all(re.fullmatch("[0-9a-f]{64}", h) for h in r[1:]) for r in observed)):
        raise ValueError("Missing same-frame linear pixel hashes")
    return [(on, off) for _, on, off in observed]


def compare_lobes(views):
    affected = {"left": [], "right": []}
    for i, (both, reverse, left, right, unbound) in enumerate(zip(
            *(views[k] for k in ("both", "reversed", "left", "right", "off")), strict=True), 24):
        neutral = unbound[0]
        if (unbound[0] != unbound[1] or any(x[1] != neutral for x in (both, reverse, left, right))
                or both != reverse):
            raise ValueError(f"Frame {i}: neutral or binding order changed pixels")
        signed = [side for side, x in (("left", left), ("right", right)) if x[0] != neutral]
        if len(signed) > 1:
            raise ValueError(f"Frame {i}: verified cheek lobes should remain separate")
        expected = {"left": left[0], "right": right[0]}[signed[0]] if signed else neutral
        if both[0] != expected:
            raise ValueError(f"Frame {i}: combined rig did not reproduce the independent view")
        for side in signed:
            affected[side].append(i)
    if not all(affected.values()):
        raise ValueError("One side did not make it to the moving screen")
    return affected


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("project", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    exe, root, out = (p.resolve(strict=False) for p in (args.runtime, args.project, args.out))
    if out == root or root in out.parents:
        raise ValueError("Evidence directory must be outside the source project")
    descriptors = {"both": root / "fate.project.json", **{
        k: root / f"corrective-{k}.project.json" for k in ("reversed", "left", "right", "off")}}
    env = {k: v for k, v in os.environ.items() if not k.startswith("FATE_NATIVE_SMOKE_")}
    env.update(FATE_NATIVE_RENDERER="vulkan", FATE_NATIVE_SMOKE_SOLE_TRACE="1",
               FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH", LP_NUM_THREADS="1")
    cfgs = [json.loads(p.read_bytes()) for p in descriptors.values()]
    for c in cfgs:
        if c["character"].get("presentation_pose_hz") != 12 or not c["character"].pop("material_profile", None):
            raise ValueError("Expected a signed 12 Hz review project")
    if not all(c == cfgs[0] for c in cfgs[1:]):
        raise ValueError("Controls differ beyond the signed look")
    digest = lambda p: sha256(p.read_bytes()).hexdigest()
    snapshot = lambda: {str(p.relative_to(root)): digest(p) for p in root.rglob("*") if p.is_file()}
    before = snapshot()
    out.mkdir()

    def case(job):
        action, lens = job
        parent = out / f"{action}-{lens}"
        parent.mkdir()
        trial = dict(env, FATE_NATIVE_SMOKE_STREET_CAMERA=f"orbit-{lens}")
        if action == "sprint":
            trial["FATE_NATIVE_SMOKE_STREET_SPRINT"] = "sprint"
        views = {}
        physical = None
        for variant, manifest in descriptors.items():
            with (parent / f"{variant}.log").open("w") as f:
                mode = "unbound" if variant == "off" else "bound"
                subprocess.run([exe, "--smoke-project-headless", manifest], cwd=parent,
                               env=dict(trial, FATE_NATIVE_SMOKE_STREET_CAMERA_MORPH=mode),
                               stdout=f, stderr=subprocess.STDOUT, check=True, timeout=300)
            log = (parent / f"{variant}.log").read_text()
            if "Doorless project smoke: 168 runtime frames" not in log:
                raise ValueError(f"{job}/{variant}: incomplete native runtime play")
            path = (rows(log, "StreetCamera", 8), rows(log, "Sole", 20))
            if physical is None:
                physical = path
            if path != physical:
                raise ValueError(f"{job}/{variant}: A/B changed motion, camera or pose")
            pixels(log, path[1], variant != "off")
            views[variant] = pixel_hashes(log)
        affected = compare_lobes(views)
        neutral = 96 - sum(map(len, affected.values()))
        return f"{action}-{lens}", dict(measure(*physical, moving=True, near=lens == "near"),
                                      exact_physical_frames_per_variant=168, samples_per_variant=96,
                                      active_frames=affected, neutral_samples=neutral,
                                      reversed_exact=96, unbound_exact=96)

    with ThreadPoolExecutor(max_workers=4) as pool:
        data = dict(pool.map(case, [(a, l) for a in ("walk", "sprint") for l in ("near", "wide")]))
    if snapshot() != before:
        raise ValueError("Probe mutated an authored input")
    receipt = dict(runtime_sha256=digest(exe), cases=data, original_files_unchanged=len(before),
                   visual_acceptance=False)
    (out / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps(receipt, indent=2))


if __name__ == "__main__":
    main()
