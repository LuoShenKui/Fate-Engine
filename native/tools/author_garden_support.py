#!/usr/bin/env python3
"""Connect the west crossings to the garden terrace in the native street."""
import argparse
import json
from pathlib import Path
import shutil

from author_station_support import ASSET_ID as STATION, walkable_glb
from author_street_crossings import ASSET_ID as JUNCTION
from author_street_shop_rows import digest, write_json

ASSET_ID = "original-garden-walkable-support"
# The original road occupies |z| <= 2.64; the older terrace already carries
# physical support west of x=-17.8. Overlap those seams by 10 mm only.
SURFACES = (
    (-17.81, -14.0, 2.63, 6.98, -.151),
    (-17.81, -14.0, -6.98, -2.63, -.151),
)
# Painted low walls, with their very same mesh used for collision. Close the
# carriageway ends and turn along the terrace, protecting the outside corner.
# The old rear wall remains unchanged; between the two returns it supplies
# the physical boundary west of the terrace.
WALLS = tuple(box for z in (-6.86, 6.62) for box in (
    (-20.30, -.27, z, 6.30, 1.12, .24, "sage"),
    (-20.32, .85, z-.025, 6.32, .14, .29, "tile"),
    (-20.55, .03, min(z, -5.92) if z < 0 else 5.92, .29,
     .82, abs(z - (-5.92 if z < 0 else 5.92))+.24, "sage"),
))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    source, out = args.source.resolve(strict=True), args.out.resolve()
    if out.exists() or out.is_relative_to(source):
        parser.error("create a separate project")
    descriptor = json.loads((source / "fate.project.json").read_bytes())
    recipe_path = Path(descriptor["recipe"])
    if recipe_path.name != str(recipe_path):
        parser.error("expected the local Recipe")
    recipe = json.loads((source / recipe_path).read_bytes())
    instances = recipe["static_instances"]
    by_id = {i["id"]: i for i in instances}
    if (recipe["name"] != "Authored Street" or recipe["steps"] or
        by_id.get(JUNCTION, {}).get("collision_mode") != "visual_only" or
        by_id.get(STATION, {}).get("collision_partition") is not True or
        ASSET_ID in by_id):
        parser.error("expected the signed station variant with visual-only garden")
    raw = walkable_glb("Garden Crossings and Painted Boundary", SURFACES, WALLS)
    fingerprint = digest(raw)
    shutil.copytree(source, out)
    asset = out / ASSET_ID
    asset.mkdir()
    (asset / "mesh.glb").write_bytes(raw)
    write_json(asset / "mesh.asset.json", {
        "asset": {"id": "fate.scene."+ASSET_ID, "version": "0.1.0",
                  "name": "Garden Walkable Crossings", "type": "SceneAsset"},
        "semantic": {"category": "environment", "subtype": "static_mesh",
                     "tags": ["original-street", "walkable-support", "garden"]},
        "runtime": {"format": "glb", "entry": "mesh.glb", "sha256": fingerprint},
        "compatibility": {"engine": ">=0.1.0", "fate_asset_protocol": ">=0.1 <0.2"},
        "dependencies": [],
        "provenance": {"author": "Fate Engine project",
                       "source": "native/tools/author_garden_support.py"},
        "license": {"id": "CC0-1.0", "commercial_use": True, "redistribution": True,
                    "derivatives": True, "attribution": "not_required"},
    })
    instances.append({"id": ASSET_ID, "asset_manifest": f"{ASSET_ID}/mesh.asset.json",
                      "runtime_sha256": fingerprint, "position_meters": [0, 0, 0],
                      "collision_mode": "mesh", "collision_partition": True})
    write_json(out / recipe_path, recipe)


if __name__ == "__main__":
    main()
