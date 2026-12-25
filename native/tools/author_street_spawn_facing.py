#!/usr/bin/env python3
"""Add a starting player heading to the same native street Recipe."""
import argparse
import json
from pathlib import Path
import shutil
from author_street_shop_rows import write_json

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path)
    p.add_argument("out",type=Path)
    a=p.parse_args()
    src,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(src):
        p.error("new separate project directory required")
    recipe=json.loads((src/"scene.recipe.json").read_bytes())
    if recipe.get("player_spawn_meters") is None or "player_spawn_facing_degrees" in recipe:
        p.error("expected playable street without authored player facing")
    recipe["player_spawn_facing_degrees"]=90
    shutil.copytree(src,out)
    write_json(out/"scene.recipe.json",recipe)

if __name__=="__main__":
    main()
