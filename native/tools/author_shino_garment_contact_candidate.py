#!/usr/bin/env python3
"""Create a non-destructive signed Shino garment surface contact candidate.

The same VRM, motion, scene, springs, skin weights and all material fields
except the opt-in skirt collision binding remain unchanged. This is a
character-specific authored collision proxy, not a visual acceptance.
"""
import argparse
import copy
import hashlib
import json
from pathlib import Path


def digest(data):
    return hashlib.sha256(data).hexdigest()


def encode(data):
    return (json.dumps(data, indent=2, ensure_ascii=False) + "\n").encode()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("project", type=Path)
    args = parser.parse_args()
    source = args.project.resolve()
    original = source.read_bytes()
    project = json.loads(original)
    root = source.parent
    mat = root / project["character"]["material_profile"]["path"]
    material_bytes = mat.read_bytes()
    if digest(material_bytes) != project["character"]["material_profile"]["sha256"]:
        raise ValueError("Material signature mismatch")
    manifest = root / project["character"]["asset_manifest"]
    asset = json.loads(manifest.read_bytes())
    runtime = manifest.parent / asset["runtime"]["entry"]
    if digest(runtime.read_bytes()) != asset["runtime"]["sha256"] or asset["runtime"]["sha256"] != "80c9eb9e37a749e4d9e93ea11dd7b86b3cadefdd708f30ab92739dca0e613446":
        raise ValueError("Expected exact reviewed Shino asset")
    profile = json.loads(material_bytes)
    original_profile = copy.deepcopy(profile)
    slot = profile["materials"]["F00_001_01_Bottoms_01_CLOTH"]
    if slot["semantic"] != "Cloth" or "garment_contact" in slot:
        raise ValueError("Already authored or invalid material")
    slot["garment_contact"] = {
        "body_slot": "F00_001_01_Body_00_SKIN",
        "pelvis": "J_Bip_C_Hips",
        "thighs": [["J_Bip_L_UpperLeg", "J_Bip_L_LowerLeg"],
                   ["J_Bip_R_UpperLeg", "J_Bip_R_LowerLeg"]],
        "waist_height": 1.045, "waist_taper": 0.10,
        "step_metres": 0.003, "max_displacement": 0.06,
        "iterations": 30,
        "body_bounds": [0.45, 1.02, 0.23],
    }
    restored = copy.deepcopy(profile)
    del restored["materials"]["F00_001_01_Bottoms_01_CLOTH"]["garment_contact"]
    assert restored == original_profile
    new_mat = root / "shino-garment-contact-review.material.json"
    new_project = root / "shino-garment-contact-review.project.json"
    if new_mat.exists() or new_project.exists():
        raise FileExistsError("Refusing to overwrite a candidate")
    content = encode(profile)
    project["character"]["material_profile"] = {
        "path": new_mat.name, "sha256": digest(content)}
    new_mat.write_bytes(content)
    new_project.write_bytes(encode(project))
    assert source.read_bytes() == original and mat.read_bytes() == material_bytes
    print(digest(content), new_project)


if __name__ == "__main__":
    main()
