#!/usr/bin/env python3
"""Compare two strict original runtime receipts against historical accepted variants.

The physical template's source geometry can differ from the independently
bound rig's neutral geometry. Preserve each variant's own exact historical
statistics, and require identical world/player/support/camera traces across
both current runs; do not assert identical cloth mesh across different shapes.
"""
import argparse
import hashlib
import json
from pathlib import Path

TRACE_COUNTS = {"Sole": 168, "Gait": 168, "Support": 168,
                "SupportSolve": 336, "StreetCamera": 168}


def require(value, reason):
    if not value:
        raise ValueError(reason)


def read(path):
    return json.loads(path.read_text())


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def traces(lines, tag):
    return [line for line in lines if line.startswith(tag + ",")]


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("historical_original", type=Path)
    p.add_argument("historical_neutral", type=Path)
    p.add_argument("current_original", type=Path)
    p.add_argument("current_neutral", type=Path)
    p.add_argument("original_log", type=Path)
    p.add_argument("neutral_log", type=Path)
    p.add_argument("output", type=Path)
    a = p.parse_args()
    require(not a.output.exists(), "receipt must be new")
    for variant, historical, current in (
        ("original", a.historical_original, a.current_original),
        ("neutral", a.historical_neutral, a.current_neutral),
    ):
        previous, now = read(historical), read(current)
        require(now.get("runtime") == "actual offscreen Vulkan", f"{variant}: missing actual runtime receipt")
        require(now.get("physical") == previous, f"{variant}: historical physical receipt mismatch")
        require(now.get("native_pose_images") == 12 and now.get("native_binocular_images") == 24,
                f"{variant}: incomplete native captures")
        require(now.get("artistic_acceptance") is False, f"{variant}: invalid scope")
    first, second = [q.read_text().splitlines() for q in (a.original_log, a.neutral_log)]
    counts = {}
    for tag, count in TRACE_COUNTS.items():
        x, y = traces(first, tag), traces(second, tag)
        require(len(x) == len(y) == count and x == y, f"{tag}: actual traces differ")
        counts[tag] = count
    variant_cloth = {}
    for tag in ("StreetJoltCloth", "StreetGarmentContact"):
        x, y = traces(first, tag), traces(second, tag)
        require(len(x) == len(y) == 168, f"{tag}: missing actual traces")
        variant_cloth[tag] = x == y
    topo = [traces(lines, "NativeJoltGarment") for lines in (first, second)]
    require(all(len(t) == 1 for t in topo), "missing original single physical cage")
    out = {"historical_original_sha256": digest(a.historical_original),
           "historical_neutral_sha256": digest(a.historical_neutral),
           "current_original_sha256": digest(a.current_original),
           "current_neutral_sha256": digest(a.current_neutral),
           "historical_receipts_exact": True,
           "exact_trace_rows": counts, "variant_cloth_trace_equal": variant_cloth,
           "original_cage": topo[0][0], "neutral_cage": topo[1][0],
           "artistic_acceptance": False}
    a.output.write_text(json.dumps(out, indent=2) + "\n")
    print(json.dumps(out, indent=2))


if __name__ == "__main__":
    main()
