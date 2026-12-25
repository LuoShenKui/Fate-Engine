#!/usr/bin/env python3
"""Exercise true face-close camera angles in the original 12 Hz native street."""
import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import hashlib
import json
import math
import os
from pathlib import Path
import subprocess

from verify_street_camera import measure, rows
from verify_street_camera_morph import pixels
from verify_street_cheek_pair import pixel_hashes


def lens_metrics(camera, sole, name):
    metrics = measure(camera, sole, moving=True, near=True,
                      expected_boom=.56)
    pitch = 0 if name == "eye" else -12
    for r, s in zip(camera, sole, strict=True):
        degrees = math.degrees(math.atan2(r[3] - r[6], math.hypot(r[2] - r[5], r[4] - r[7])))
        if abs(degrees - pitch) > .015 or abs(r[6] - (s[6] + 1.50)) > .001:
            raise ValueError(f"{name}: incorrect lens or focus placement at frame {r[0]}")
    return dict(metrics, world_pitch_degrees=pitch)


def review(log, sole, bound):
    result = pixels(log, sole, bound)
    checks = pixel_hashes(log)
    angles = {}
    primitives = set()
    observed = set()
    for r in csv.reader(log.splitlines()):
        if not r or r[0] != "StreetCameraMorphWeight":
            continue
        frame, slot, target = int(r[1]), int(r[2]), int(r[7])
        x, y, z, weight = map(float, r[3:7])
        if not all(map(math.isfinite, (x, y, z, weight))):
            raise ValueError("Invalid head-relative optics sample")
        value = (math.degrees(math.atan2(x, z)), math.degrees(math.atan2(y, math.hypot(x, z))), weight)
        targets = angles.setdefault(frame, {})
        if (frame, slot, target) in observed or (target in targets and targets[target] != value):
            raise ValueError("Duplicate or disagreeing face-primitive evaluation")
        observed.add((frame, slot, target))
        primitives.add((slot, target))
        targets[target] = value
    if bound and (set(angles) != set(range(24, 120)) or any(len(a) != 2 for a in angles.values())
                  or len(observed) != 96 * len(primitives)):
        raise ValueError("Missing the two corrective targets' head-space traces")
    rear = 0
    for frame, by_target in angles.items():
        samples = by_target.values()
        if all(abs(yaw) >= 135 for yaw, _, _ in samples):
            if any(weight for _, _, weight in samples) or checks[frame - 24][0] != checks[frame - 24][1]:
                raise ValueError(f"Rear-angle leak on frame {frame}")
            rear += 1
    if bound and not rear:
        raise ValueError("Lens failed to exercise the rear angles")
    if not bound and angles:
        raise ValueError("Unbound mesh still evaluated corrective targets")
    target_ids = sorted({target for value in angles.values() for target in value})
    peaks = {target: max(value[target][2] for value in angles.values()) for target in target_ids}
    return result | {"rear_frames_exact": rear, "peak_weights": peaks}, checks


def read_case(path):
    log = path.read_text()
    if ("Doorless project smoke: 168 runtime frames" not in log
            or not log.rstrip().endswith("Fate Native Room GPU bootstrap exited cleanly.")):
        raise ValueError(f"{path.name}: incomplete native run")
    return log, rows(log, "StreetCamera", 8), rows(log, "Sole", 20)


def verify_raw(directory, expected):
    size = 640 * 360 * 4
    with (directory / "enabled.rgba").open("rb") as on, (directory / "disabled.rgba").open("rb") as off:
        for index, hashes in enumerate(expected, 24):
            samples = (on.read(size), off.read(size))
            if any(len(data) != size for data in samples) or tuple(
                    hashlib.sha256(data).hexdigest() for data in samples) != hashes:
                raise ValueError(f"{directory.name}: raw RGBA mismatch at frame {index}")
        if on.read(1) or off.read(1):
            raise ValueError(f"{directory.name}: excess raw frames")


def evaluate(out, action, lens, old_sole):
    retuned = out / f"{action}-{lens}-retuned"
    ret, camera, sole = read_case(retuned.with_suffix(".log"))
    ref, ref_camera, ref_sole = read_case(out / f"{action}-{lens}-reference.log")
    off, off_camera, off_sole = read_case(out / f"{action}-{lens}-off.log")
    if sole != old_sole or sole != ref_sole or sole != off_sole or camera != ref_camera or camera != off_camera:
        raise ValueError(f"{action}-{lens}: camera/pose/physics changed")
    result, tuned_hash = review(ret, sole, True)
    original, ref_hash = review(ref, sole, True)
    _, off_hash = review(off, sole, False)
    if any(a[1] != b[1] or b[1] != c[0] or c[0] != c[1]
           for a, b, c in zip(tuned_hash, ref_hash, off_hash, strict=True)):
        raise ValueError(f"{action}-{lens}: neutral render is not exact")
    verify_raw(retuned.with_suffix(".rgba"), tuned_hash)
    return dict(lens_metrics(camera, sole, lens), retuned=result, reference=original, verified_raw_pairs=len(tuned_hash),
                changed_vs_earlier_fit=sum(a[0] != b[0] for a, b in zip(tuned_hash, ref_hash, strict=True)))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("runtime", "reference", "retuned", "out"):
        parser.add_argument(name, type=Path)
    args = parser.parse_args()
    exe, reference, retuned, out = [p.resolve() for p in (args.runtime, args.reference, args.retuned, args.out)]
    if any(out == root or root in out.parents for root in (reference, retuned)):
        raise ValueError("Evidence must be outside the authored projects")
    digest = lambda p: hashlib.sha256(p.read_bytes()).hexdigest()
    snapshot = lambda: {str(p): digest(p) for root in (reference, retuned) for p in root.rglob("*") if p.is_file()}
    before = snapshot()
    env = {k: v for k, v in os.environ.items() if not k.startswith("FATE_NATIVE_SMOKE_")}
    env.update(FATE_NATIVE_RENDERER="vulkan", FATE_NATIVE_SMOKE_SOLE_TRACE="1",
               FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH", LP_NUM_THREADS="1")
    out.mkdir()

    def run(action, lens, variant, root=retuned, descriptor="fate.project.json", mode=None, raw=False):
        case = out / f"{action}-{lens}-{variant}"
        opts = dict(env, FATE_NATIVE_SMOKE_STREET_CAMERA=f"orbit-{lens}")
        if action == "sprint":
            opts["FATE_NATIVE_SMOKE_STREET_SPRINT"] = "sprint"
        if mode:
            opts["FATE_NATIVE_SMOKE_STREET_CAMERA_MORPH"] = mode
        if raw:
            opts["FATE_NATIVE_SMOKE_STREET_MORPH_SEQUENCE"] = str(case.with_suffix(".rgba"))
        path = case.with_suffix(".log")
        with path.open("x") as capture:
            subprocess.run([exe, "--smoke-project-headless", root / descriptor], cwd=out, env=opts,
                           stdout=capture, stderr=subprocess.STDOUT, check=True, timeout=300)
        return read_case(path)

    def action_cases(action):
        _, old_camera, old_sole = run(action, "near", "legacy")
        measure(old_camera, old_sole, moving=True, near=True)
        results = {}
        for lens in ("eye", "low"):
            run(action, lens, "retuned", mode="bound", raw=True)
            run(action, lens, "reference", root=reference, mode="bound")
            run(action, lens, "off", descriptor="corrective-off.project.json", mode="unbound")
            results[f"{action}-{lens}"] = evaluate(out, action, lens, old_sole)
        return results

    with ThreadPoolExecutor(max_workers=2) as pool:
        walk, sprint = pool.map(action_cases, ("walk", "sprint"))
    if snapshot() != before:
        raise ValueError("Mutated authored inputs")
    result = dict(runtime_sha256=digest(exe), cases=walk | sprint, per_case_trajectory=168,
                  unmodified_project_files=len(before), neutral_hashes_exact=True, art_accepted=False)
    (out / "receipt.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result))


if __name__ == "__main__":
    main()
