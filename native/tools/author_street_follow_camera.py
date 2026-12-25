#!/usr/bin/env python3
"""Set the playable street's authored opening shot without changing assets."""
import argparse
import json
from pathlib import Path
import shutil

from author_street_shop_rows import write_json

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path)
    parser.add_argument("out",type=Path)
    args=parser.parse_args()
    src,out=args.source.resolve(strict=True),args.out.resolve()
    if out.exists() or out.is_relative_to(src):
        parser.error("new separate project directory required")
    project=json.loads((src/"fate.project.json").read_bytes())
    # This specific sample uses a single Recipe and known spawn.
    recipe=json.loads((src/"scene.recipe.json").read_bytes())
    if recipe.get("player_spawn_meters") is None or "follow_camera" in recipe:
        parser.error("expected an unmodified playable street Recipe")
    if not project.get("character"):
        parser.error("expected a bound character")
    recipe["follow_camera"]={"yaw_degrees":90,"pitch_degrees":11,"boom_meters":3.6}
    shutil.copytree(src,out)
    write_json(out/"scene.recipe.json",recipe)

if __name__=="__main__":
    main()
