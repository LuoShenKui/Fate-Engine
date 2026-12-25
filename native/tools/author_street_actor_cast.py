#!/usr/bin/env python3
"""Opt the existing signed scene-shadow profiles into real actor silhouette casting."""
import argparse
import json
from pathlib import Path
import shutil

from author_street_returns import ASSET_ID
from author_street_shop_rows import digest, write_json


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path)
    p.add_argument("out",type=Path)
    a=p.parse_args()
    source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source):
        p.error("new separate project directory required")
    project=json.loads((source/"fate.project.json").read_bytes())
    route=Path(project["recipe"])
    if route.name!=str(route):
        p.error("expected local Recipe")
    recipe=json.loads((source/route).read_bytes())
    if not any(i["id"]==ASSET_ID for i in recipe["static_instances"]):
        p.error("expected original dressed street")
    staged=[]
    for ref in project["fidelity"]["presets"]:
        f=Path(ref["path"])
        if f.is_absolute() or ".." in f.parts:
            p.error("preset must be inside this project")
        b=(source/f).read_bytes()
        if digest(b)!=ref["sha256"]:
            p.error("preset digest mismatch")
        d=json.loads(b)
        style=d.get("scene_shadows",{})
        if set(style)!={"strength","softness_texels","tint_linear"}:
            p.error("expected the static-only signed shadow style")
        style["actor_cast"]=True
        staged.append((ref,f,d))
    shutil.copytree(source,out)
    for ref,name,data in staged:
        write_json(out/name,data)
        ref["sha256"]=digest((out/name).read_bytes())
    write_json(out/"fate.project.json",project)


if __name__=="__main__":
    main()
