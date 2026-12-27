#!/usr/bin/env python3
"""Create a reversible, exact-GLB-bound v1 NPR face-width manifest candidate.
No GLB writes. Native load and visual/animation QA remain the acceptance gates.
"""
import argparse
import hashlib
import json
from pathlib import Path


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    source = args.manifest.resolve(strict=True)
    output = args.output.resolve()
    if source.parent != output.parent or source == output or output.exists():
        parser.error("Create a new manifest in the original asset directory; never overwrite.")
    document = json.loads(source.read_bytes())
    runtime = document["runtime"]
    glb = (source.parent / runtime["entry"]).resolve(strict=True)
    if runtime.get("format") != "glb" or not glb.is_file() or source.parent not in glb.parents:
        parser.error("Expected an embedded, asset-local GLB.")
    with glb.open("rb") as f:
        digest = hashlib.file_digest(f, "sha256").hexdigest()
    if digest != runtime["sha256"]:
        parser.error("Source GLB SHA-256 mismatch.")
    if "face_width_identity" in document:
        parser.error("Source already declares a face-width recipe.")
    # Known normalized VRoid eye hierarchy. Native loader validates exact names,
    # topology, bind transforms, skin ownership and the supported endpoint.
    document["face_width_identity"] = dict(
        version=1, asset_sha256=digest, mesh=0, head="J_Bip_C_Head",
        eye_sets=["J_Adj_L_FaceEyeSet", "J_Adj_R_FaceEyeSet"],
        eyes=["J_Adj_L_FaceEye", "J_Adj_R_FaceEye"])
    with output.open("x", encoding="utf-8") as f:
        json.dump(document, f, indent=2, ensure_ascii=False)
        f.write("\n")
    print(f"Candidate {output.name}; GLB SHA-256 unchanged {digest}. Native QA required.")


if __name__ == "__main__":
    main()
