#!/usr/bin/env python3
"""Compare original and corrective-only Shino exposure pairs from native Vulkan."""
import argparse
from hashlib import sha256
import json
from pathlib import Path

from PIL import Image, ImageChops


def load(folder):
    report = json.loads((folder / "face-layer-comparison.json").read_text())
    if (report["result"] != "passed" or not report["all_off_replays_exact"]
            or report["rear_changed_rgb_pixels"] != 0 or len(report["cases"]) != 56):
        raise ValueError(f"{folder}: missing complete native face-layer evidence")
    return report


def capture(folder, entry):
    image_file = folder / entry["file"]
    if sha256(image_file.read_bytes()).hexdigest() != entry["sha256"]:
        raise ValueError(f"Capture does not match receipt: {image_file}")
    with Image.open(image_file) as image:
        return image.convert("RGB")


def verify(baseline, candidate, side):
    expected = {"left": {-45}, "right": {45}, "both": {-45, 45}}[side]
    plain, altered = load(baseline), load(candidate)
    controls = ("schema", "scene_sha256", "recipe_sha256", "character_sha256",
                "fidelity", "viewport_samples", "outlines", "resolution", "renderer")
    if any(plain[k] != altered[k] for k in controls) or plain["material_sha256"] == altered["material_sha256"]:
        raise ValueError("A/B must use the same scene, mesh and Fidelity; only the signed bindings may differ")
    receipts = []
    samples = set()
    for a, b in zip(plain["cases"], altered["cases"], strict=True):
        keys = ("clip", "pose_seconds", "distance_m", "angle_degrees", "eye", "target")
        if any(a[k] != b[k] for k in keys):
            raise ValueError(f"Different authored poses or cameras: {a} vs {b}")
        case = tuple(a[k] for k in keys[:4])
        if case in samples:
            raise ValueError(f"Duplicate exposure: {case}")
        samples.add(case)
        if len(a["images"]) != 3 or len(b["images"]) != 3:
            raise ValueError(f"Missing off/on/off replay: {case}")
        for row in (a, b):
            if row["images"][0]["linear_rgba_sha256"] != row["images"][2]["linear_rgba_sha256"]:
                raise ValueError(f"Neutral replay changed: {case}")
        off, on, replay = (capture(baseline, x) for x in a["images"])
        fixed_off, fixed_on, fixed_replay = (capture(candidate, x) for x in b["images"])
        if off.size != fixed_off.size or off.tobytes() != replay.tobytes() or fixed_off.tobytes() != fixed_replay.tobytes():
            raise ValueError(f"Different capture size or replay: {case}")
        # Compare signed RGB deltas. An absolute delta could hide an inverted change.
        if (ImageChops.subtract(on, off).tobytes() != ImageChops.subtract(fixed_on, fixed_off).tobytes()
                or ImageChops.subtract(off, on).tobytes() != ImageChops.subtract(fixed_off, fixed_on).tobytes()):
            raise ValueError(f"Corrective altered the eye-layer delta: {case}")
        diff = ImageChops.difference(off, fixed_off)
        red, green, blue = diff.split()
        changed = sum(ImageChops.lighter(ImageChops.lighter(red, green), blue).histogram()[1:])
        linear_changed = any(x["linear_rgba_sha256"] != y["linear_rgba_sha256"]
                             for x, y in zip(a["images"], b["images"], strict=True))
        covered = (linear_changed and 0 < changed < 1400) if case[3] in expected else (not linear_changed and changed == 0)
        if not covered:
            raise ValueError(f"Unapproved coverage: {case} affected {changed} pixels")
        receipts.append({"case": case, "changed_rgb_pixels": changed, "bbox": diff.getbbox()})
    if any(sum(r["changed_rgb_pixels"] > 0 and r["case"][3] == angle for r in receipts) != 8
           for angle in expected):
        raise ValueError(f"Expected eight captures per target angle in {expected}")
    return {"side": side, "active_cases": 8 * len(expected), "neutral_cases": 56 - 8 * len(expected),
            "exact_eye_delta_cases": 56,
            "visual_acceptance": False, "cases": receipts}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--side", required=True, choices=("left", "right", "both"))
    args = parser.parse_args()
    print(json.dumps(verify(args.baseline, args.candidate, args.side), indent=2))
