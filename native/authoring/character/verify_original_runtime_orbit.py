#!/usr/bin/env python3
"""Verify native original physical Project orbit + binocular capture evidence.

Run actual --smoke-project-headless with SOLE_TRACE=1, GAIT_PHASE=1,
STREET_CAMERA=orbit-wide, STREET_POSE_CAPTURE=<new private dir>,
STEREO_CAPTURE=1 and the original project's exact sole material.
Requires the existing stricter original-physical gate, not a replacement.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path
import subprocess
import sys

FRAMES = (26, 40, 49, 60, 71, 82, 93, 105, 118, 140, 155, 167)


def require(value, message):
    if not value:
        raise ValueError(message)


def rows(lines, tag):
    return [line.split(",")[1:] for line in lines if line.startswith(tag + ",")]


def numeric_frames(lines, tag, width):
    table = [tuple(map(float, r)) for r in rows(lines, tag)]
    require(len(table) == 168 and all(len(r) == width for r in table), f"bad {tag} rows")
    require([r[0] for r in table] == list(range(168)), f"bad {tag} frame sequence")
    require(all(math.isfinite(x) for r in table for x in r), f"nonfinite {tag}")
    return table


def raw_proof(path, width, height, entries):
    file_hash = hashlib.sha256()
    digests = []
    with path.open("rb") as data:
        for entry in entries:
            image = data.read(width * height * 4)
            require(len(image) == width * height * 4, "truncated raw capture")
            digest = hashlib.sha256(image).hexdigest()
            require(digest == entry[-1], "raw frame digest mismatch")
            # Color signal check only; this cannot measure artistic fidelity.
            rgb_samples = {image[i:i+3] for i in range(0, len(image), 4 * 97)}
            require(len(rgb_samples) > 16, "blank/uniform composed capture")
            file_hash.update(image)
            digests.append(digest)
        require(not data.read(1), "unexpected trailing raw bytes")
    return file_hash.hexdigest(), digests


def verify(log, captures, output):
    require(__debug__, "optimized Python would disable existing physical assertions")
    require(not output.exists() and not output.with_suffix(".physical.json").exists(), "receipt must be new")
    lines = log.read_text().splitlines()
    require("Actual renderer: Vulkan" in lines, "not actual Vulkan")
    require(lines[-1] == "Fate Native Room GPU bootstrap exited cleanly.", "runtime did not exit cleanly")
    require(any("Doorless project smoke: 168 runtime frames" in line for line in lines), "missing complete runtime")
    camera = numeric_frames(lines, "StreetCamera", 8)
    sole = numeric_frames(lines, "Sole", 20)
    require(all(r[1] == 1 for r in camera), "follow camera disengaged")
    angles = [math.atan2(r[5] - r[2], r[7] - r[4]) for r in camera]
    deltas = [math.remainder(b - a, math.tau) for a, b in zip(angles, angles[1:])]
    # Same continuous winding/camera step criteria as verify_street_camera.py.
    require(all(abs(d) <= .11 for d in deltas), "camera angle jump")
    sweep = sum(deltas[23:119])
    require(math.tau < sweep < math.tau + .6 and min(deltas[23:119]) > .04,
            "camera did not wind continuously through one full turn")
    require(all(r[2] == 1 and abs(r[3] - 1.875) < .01 for r in sole[24:120]),
            "original signed 1.875m/s jog not moving+grounded during orbit")
    held = sum(not sole[f][1] and abs(deltas[f-1]) > .04 for f in range(24, 120))
    require(held >= 70, "camera stopped on held poses")
    require(30 <= sum(r[1] for r in sole) <= 36 and all(r[3] < .01 for r in sole[150:]),
            "pose cadence or stop failed")
    require(rows(lines, "StreetPoseCaptureResolution") == [["1280", "720"]], "unexpected pose resolution")
    require(rows(lines, "StereoPoseCaptureResolution") == [["960", "540", "0.064"]], "unexpected eye resolution/IPD")
    require(rows(lines, "StreetPoseCaptureSummary") == [["12", "1"]], "pose replay incomplete")
    require(rows(lines, "StereoPoseCaptureSummary") == [["24", "1"]], "binocular replay incomplete")
    pose = rows(lines, "StreetPoseCapture")
    stereo = rows(lines, "StereoPoseCapture")
    require([int(r[0]) for r in pose] == list(FRAMES), "wrong native pose frames")
    require([(int(r[0]), int(r[1])) for r in stereo] == [(f, i) for f in FRAMES for i in (0, 1)],
            "wrong native binocular frames or eye IDs")
    require(rows(lines, "StereoEyeContent") == [[str(f), "0", "1"] for f in FRAMES],
            "eye content invalid or unexpected blackout")
    pose_sha, pose_frames = raw_proof(captures / "pose.rgba", 1280, 720, pose)
    stereo_sha, stereo_frames = raw_proof(captures / "stereo.rgba", 960, 540, stereo)
    require(len(set(pose_frames)) == 12, "duplicate pose views")
    require(all(stereo_frames[i] != stereo_frames[i+1] for i in range(0, 24, 2)),
            "identical binocular eye images")
    # Derive actual, separated azimuth samples from native camera trace, not
    # assumed fixed angles or synthesized renders. Six bins form evidence only.
    yaw0 = angles[FRAMES[0]]
    degree = [(math.degrees(angles[f] - yaw0) % 360) for f in FRAMES]
    # Choose six approximately equally spaced azimuths, minimizing error.
    six = []
    for target in range(0, 360, 60):
        i = min(range(9), key=lambda idx: abs(math.remainder(degree[idx] - target, 360)))
        six.append((FRAMES[i], degree[i], pose_frames[i]))
        require(abs(math.remainder(degree[i] - target, 360)) <= 30, "six azimuth sectors not covered")
    require(len({f for f, _, _ in six}) == 6, "six native camera views not independent")
    physical_file = output.with_suffix(".physical.json")
    subprocess.run([sys.executable, str(Path(__file__).with_name("verify_original_physical.py")),
                    str(log), str(physical_file)], check=True)
    result = {
        "physical": json.loads(physical_file.read_text()),
        "runtime": "actual offscreen Vulkan",
        "degree_sweep": math.degrees(sweep),
        "camera_updates_held_pose": held,
        "max_camera_step_degree": math.degrees(max(map(abs, deltas))),
        "native_pose_images": 12, "native_binocular_images": 24,
        "stereo_ipd_m": .064, "pose_raw_sha256": pose_sha, "stereo_raw_sha256": stereo_sha,
        "six_actual_views": [{"frame": f, "azimuth_relative_deg": d, "raw_sha256": sha} for f, d, sha in six],
        "artistic_acceptance": False, "hardware_fps_accepted": False,
        "binocular_scope": "same logical published pose, independent eye replay"
    }
    output.write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("log", type=Path)
    parser.add_argument("captures", type=Path)
    parser.add_argument("receipt", type=Path)
    args = parser.parse_args()
    verify(args.log, args.captures, args.receipt)
