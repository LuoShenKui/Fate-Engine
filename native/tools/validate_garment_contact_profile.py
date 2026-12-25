#!/usr/bin/env python3
"""Signed native profile acceptance and negative controls for garment clearance."""
import argparse
import copy
import hashlib
import json
from pathlib import Path
import subprocess


def encode(value):
    return (json.dumps(value, indent=2, ensure_ascii=False) + "\n").encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("project", type=Path)
    parser.add_argument("receipt", type=Path)
    args = parser.parse_args()
    project = args.project.resolve()
    directory = project.parent
    config = json.loads(project.read_bytes())
    reference = config["character"]["material_profile"]
    material = directory / reference["path"]
    original = material.read_bytes()
    assert hashlib.sha256(original).hexdigest() == reference["sha256"]
    profile = json.loads(original)
    slot = "F00_001_01_Bottoms_01_CLOTH"
    binding = profile["materials"][slot]["garment_contact"]
    original_project = project.read_bytes()
    runtime = args.runtime.resolve()
    valid = subprocess.run([runtime, "--check-project", project],
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    if valid.returncode:
        raise RuntimeError("Valid garment binding rejected: " + valid.stdout)
    mutations = {
        "unknown_field": {"unknown": 4},
        "bool_step": {"step_metres": True},
        "too_far": {"max_displacement": .5},
        "too_many_iterations": {"iterations": 999},
        "bad_pelvis": {"pelvis": "missing"},
        "same_thigh_twice": {"thighs": [binding["thighs"][0]] * 2},
        "invalid_body_slot": {"body_slot": slot},
        "reversed_bounds": {"body_bounds": [1.02, .45, .23]},
    }
    if "hem_max_drop_metres" in binding:
        mutations.update({
            "hem_bool": {"hem_max_drop_metres": True},
            "hem_zero": {"hem_max_drop_metres": 0},
            "hem_unbounded": {"hem_max_drop_metres": .061},
        })
    receipts = {}
    for name, updates in mutations.items():
        bad = copy.deepcopy(profile)
        bad["materials"][slot]["garment_contact"].update(updates)
        payload = encode(bad)
        descriptor = copy.deepcopy(config)
        name = "garment-invalid-" + name
        new_profile = directory / (name + ".material.json")
        new_project = directory / (name + ".project.json")
        descriptor["character"]["material_profile"] = {
            "path": new_profile.name, "sha256": hashlib.sha256(payload).hexdigest()}
        if new_profile.exists() or new_project.exists():
            raise FileExistsError("Refusing to overwrite an existing negative fixture")
        try:
            with new_profile.open("xb") as f:
                f.write(payload)
            with new_project.open("xb") as f:
                f.write(encode(descriptor))
            trial = subprocess.run([runtime, "--check-project", new_project],
                                   stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
            receipts[name] = {"exit": trial.returncode, "output": trial.stdout}
            if trial.returncode == 0:
                raise RuntimeError(name + " was incorrectly accepted")
        finally:
            new_project.unlink(missing_ok=True)
            new_profile.unlink(missing_ok=True)
    assert material.read_bytes() == original and project.read_bytes() == original_project
    args.receipt.write_text(json.dumps({"valid": valid.stdout,
                                       "rejected": receipts,
                                       "source_unchanged": True}, indent=2) + "\n")
    print(f"Valid profile accepted, {len(receipts)} malformed signed variants rejected")


if __name__ == "__main__":
    main()
