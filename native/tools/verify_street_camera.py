#!/usr/bin/env python3
"""Check the same authored 12 Hz street in the native Vulkan smoke runtime.

The world-space input is held identical on purpose: real WASD is camera-relative.
This checks view/input/physics coupling, not per-pixel NPR quality.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import math
import os
import re
from pathlib import Path
import subprocess


def rows(log, tag, width):
    result = [tuple(float(value) for value in line[len(tag) + 1:].split(","))
              for line in log.splitlines() if line.startswith(tag + ",")]
    if (len(result) != 168 or any(len(r) != width for r in result)
            or [r[0] for r in result] != list(range(168))
            or not all(math.isfinite(v) for r in result for v in r)):
        raise ValueError(f"Missing/invalid {tag} trace")
    return result


def measure(camera, sole, moving, near, *, expected_boom=None):
    if any(row[1] != 1 for row in camera):
        raise ValueError("Follow-camera unexpectedly disengaged")
    angles = [math.atan2(r[5] - r[2], r[7] - r[4]) for r in camera]
    deltas = [math.remainder(b - a, math.tau) for a, b in zip(angles, angles[1:])]
    during_orbit = deltas[23:119]
    if any(abs(v) > .11 for v in deltas):
        raise ValueError("Camera angle jumped")
    if moving:
        if not (math.tau < sum(during_orbit) < math.tau + .6
                and min(during_orbit) > .04):
            raise ValueError("Measured camera never continuously wound through one full turn")
    elif max(map(abs, deltas)) > 1e-4:
        raise ValueError("Fixed camera changed heading")
    if not all(r[2] == 1 and r[3] > 2.0 for r in sole[24:120]):
        raise ValueError("Orbit did not occur while the avatar was moving and grounded")
    held = sum(not sole[f][1] and abs(deltas[f - 1]) > .04 for f in range(24, 120))
    if moving and held < 70:
        raise ValueError("Camera stopped updating on held poses")
    median_boom = sorted(math.dist(r[2:5], r[5:8]) for r in camera[24:120])[48]
    expected = expected_boom if expected_boom is not None else (.95 if near else 3.6)
    # Jolt may shorten the boom on individual occluded frames. The fixture must
    # still exercise the intended zoom state and never grow beyond it.
    if abs(median_boom - expected) > .015 or any(
            math.dist(r[2:5], r[5:8]) > expected + .015 for r in camera):
        raise ValueError("The placed camera did not reach the intended zoom framing")
    return {"degree_sweep": round(math.degrees(sum(during_orbit)), 2),
            "camera_updates_on_held_poses": held, "median_boom_metres": round(median_boom, 3)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("descriptor", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--sprint", action="store_true", help="Same configured Shift burst; fixed close-up is a verified crop control")
    args = parser.parse_args()
    runtime = args.runtime.resolve(strict=True)
    descriptor = args.descriptor.resolve(strict=True)
    out = args.out.resolve()
    cfg = json.loads(descriptor.read_bytes())
    if cfg.get("character", {}).get("presentation_pose_hz") != 12:
        raise ValueError("Expected the same authored 12 Hz street, not a continuous-pose fixture")
    out.mkdir()
    watched = [descriptor, descriptor.parent / "scene.recipe.json"]
    digest = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
    before = tuple(map(digest, watched))
    env = dict(os.environ, FATE_NATIVE_SMOKE_SOLE_TRACE="1",
               FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH")
    env.pop("FATE_NATIVE_SMOKE_STREET_SPRINT", None)
    if args.sprint:
        env["FATE_NATIVE_SMOKE_STREET_SPRINT"] = "sprint"

    def run(mode):
        dst = out / f"{mode}.log"
        with dst.open("w") as capture:
            subprocess.run([runtime, "--smoke-project-headless", descriptor],
                           env=dict(env, FATE_NATIVE_SMOKE_STREET_CAMERA=mode),
                           cwd=out, stdout=capture, stderr=subprocess.STDOUT,
                           check=True, timeout=300)
        log = dst.read_text()
        if "Doorless project smoke: 168 runtime frames" not in log:
            raise ValueError(f"{mode}: incomplete Vulkan rehearsal")
        sole = rows(log, "Sole", 20)
        if sum(r[1] for r in sole) not in range(30, 37) or any(r[3] >= .01 for r in sole[150:]):
            raise ValueError(f"{mode}: changed cadence or stop")
        result = measure(rows(log, "StreetCamera", 8), sole,
                         mode.startswith("orbit"), mode.endswith("near"))
        if args.sprint:
            sprint = re.findall(r"drawable=(\d+); held=\d+; expired=\d+; effect-only pixels=(\d+)", log)
            if len(sprint) != 1:
                raise ValueError(f"{mode}: missing exact sprint receipt")
            drawable, pixels = map(int, sprint[0])
            if mode == "fixed-near":
                crop = [line.split(",")[1:] for line in log.splitlines() if line.startswith("StreetSmearCrop,")]
                if (not drawable or pixels or len(crop) != drawable
                        or any(int(r[0]) != i or not math.isfinite(float(r[1])) or float(r[1]) <= 1
                               or r[2:] != ["0", "1"] for i, r in enumerate(crop, 1))):
                    raise ValueError("Fixed close-up did not prove the streak was fully cropped")
                result["minimum_projected_y"] = min(float(r[1]) for r in crop)
            elif not pixels:
                raise ValueError(f"{mode}: no visible repeatable smear")
            result.update(drawable_smear_frames=drawable, effect_only_pixel_samples=pixels)
        return [r[:8] for r in sole], result

    modes = "fixed-near", "orbit-near", "orbit-wide"
    if args.sprint:
        modes += ("fixed-wide",)
    with ThreadPoolExecutor(2) as executor:
        cases = list(executor.map(run, modes))
    if not all(case[0] == cases[0][0] for case in cases):
        raise ValueError("Camera changed exact pose cadence, physics trajectory, facing or stop")
    if tuple(map(digest, watched)) != before:
        raise ValueError("Play changed the authored project")
    receipt = {"runtime_sha256": digest(runtime), "descriptor_sha256": before[0],
               "recipe_sha256": before[1], "sprint": args.sprint,
               "frames_per_case": 168, "physics_and_cadence_exact_match": True,
               "cases": {name: case[1] for name, case in zip(modes, cases)}}
    (out / "summary.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps(receipt))


if __name__ == "__main__":
    main()
