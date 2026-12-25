#!/usr/bin/env python3
"""Reject a left-pitch candidate if it perturbs the right or the unbound street."""
import argparse
import csv
import json
from pathlib import Path

from verify_street_camera import rows
from verify_street_cheek_pair import pixel_hashes


def counts(log):
    return {int(r[1]): int(r[3]) for r in csv.reader(log.splitlines())
            if r and r[0] == "StreetCameraMorph" and r[4] == "1"}


def compare(before, after):
    baseline, candidate = (json.loads((d / "receipt.json").read_bytes()) for d in (before, after))
    cases = baseline["cases"]
    if cases.keys() != candidate["cases"].keys() or len(cases) != 4:
        raise ValueError("Expected the same four completed signed pair probes")
    receipt = {}
    for case, original in cases.items():
        tuned = candidate["cases"][case]
        a, b = ((d / case / "both.log").read_text() for d in (before, after))
        if any(rows(a, k, n) != rows(b, k, n) for k, n in (("StreetCamera", 8), ("Sole", 20))):
            raise ValueError(f"{case}: camera, physics or sampled pose changed")
        ha, hb = pixel_hashes(a), pixel_hashes(b)
        right = original["active_frames"]["right"]
        if right != tuned["active_frames"]["right"]:
            raise ValueError(f"{case}: changed right activation")
        left = set(original["active_frames"]["left"]) | set(tuned["active_frames"]["left"])
        if any(x[1] != y[1] or (i not in left and x[0] != y[0])
               for i, (x, y) in enumerate(zip(ha,hb,strict=True), 24)):
            raise ValueError(f"{case}: changed a neutral or right frame")
        if left.intersection(right):
            raise ValueError(f"{case}: candidate left crossed into right")
        ca, cb = counts(a), counts(b)
        if ca.keys() != cb.keys() or len(ca) != 96:
            raise ValueError(f"{case}: incomplete pixel counts")
        old, new = max(ca[i] for i in left), max(cb[i] for i in left)
        if not (0 < old < new):
            raise ValueError(f"{case}: left did not improve over the old fit")
        receipt[case] = dict(previous_left_peak_pixels=old, candidate_left_peak_pixels=new,
                             unchanged_right_samples=len(right), unchanged_unbound_samples=96,
                             exact_camera_pose_frames=168)
    return dict(cases=receipt, art_acceptance=False)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline", type=Path)
    parser.add_argument("candidate", type=Path)
    args = parser.parse_args()
    print(json.dumps(compare(args.baseline, args.candidate), indent=2))
