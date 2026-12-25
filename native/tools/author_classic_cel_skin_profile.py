#!/usr/bin/env python3
"""Create a non-destructive Classic Cel skin/actor-light review profile.

The scene key and all environment settings are preserved. Both review variants
use the same material-local skin ramps; the second changes only actor key space.
The caller chooses the separately authored normal-transfer character asset.
"""
import argparse
import hashlib
import json
from pathlib import Path


def digest(data):
    return hashlib.sha256(data).hexdigest()


def encoded(data):
    return (json.dumps(data, ensure_ascii=False, indent=2) + "\n").encode()


def author(source, output):
    original = source.read_bytes()
    profile = json.loads(original)
    if profile.get("id") != "classic-cel" or not profile.get("runtime_supersample"):
        raise ValueError("Expected the Classic Cel 2x review profile")
    ramp_path = source.parent / profile["ramp"]
    original_ramp = ramp_path.read_bytes()
    if digest(original_ramp) != profile["ramp_sha256"]:
        raise ValueError("Original ramp digest mismatch")
    ramp = json.loads(original_ramp)
    if ramp["materialOverrides"]:
        raise ValueError("Refusing to discard existing material overrides")

    def skin(region, shadow):
        return dict(semantic="Skin", region=region, ramp=dict(
            colors=[dict(zip(("r", "g", "b"), shadow)), dict(r=.98, g=.98, b=1.0)],
            thresholds=[.64], softness=[.012], antialias=True))
    ramp["materialOverrides"] = [skin("", (.65, .49, .54)), skin("Face", (.76, .57, .61))]
    # Ensure that no authored file is silently overwritten.
    output.mkdir()
    for mode in ("warm", "camera"):
        name = f"classic-cel-normal-{mode}"
        raw = encoded(ramp)
        p = dict(profile, ramp=f"{name}.ramp.json", ramp_sha256=digest(raw))
        if mode == "camera":
            p.update(actor_key_light=[.46, .35, -.81], actor_key_space="camera")
        (output / p["ramp"]).write_bytes(raw)
        (output / f"{name}.json").write_bytes(encoded(p))
    if source.read_bytes() != original or ramp_path.read_bytes() != original_ramp:
        raise ValueError("Source changed during authoring")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    author(args.source, args.output)
