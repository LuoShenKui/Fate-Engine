#!/usr/bin/env python3
"""Enable a linear-tinted environment cast shadow in signed street presets."""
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
    p.add_argument("--sunny-scene",action="store_true",
                   help="Use a high, angled scene key without redirecting any character key")
    a=p.parse_args()
    source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source):
        p.error("new separate project directory required")
    project=json.loads((source/"fate.project.json").read_bytes())
    r=Path(project["recipe"])
    if r.name!=str(r):
        p.error("expected local recipe")
    recipe=json.loads((source/r).read_bytes())
    if not any(i["id"]==ASSET_ID for i in recipe["static_instances"]):
        p.error("expected the verified painted street")
    if a.sunny_scene and recipe.get("scene_key_light_overrides",{}):
        p.error("expected the original street without a preexisting authored scene key")
    staged=[]
    for ref in project["fidelity"]["presets"]:
        name=Path(ref["path"])
        if name.is_absolute() or ".." in name.parts:
            p.error("preset must be in this project")
        raw=(source/name).read_bytes()
        if digest(raw)!=ref["sha256"]:
            p.error("preset source digest mismatch")
        data=json.loads(raw)
        if "scene_shadows" in data:
            p.error("preset already has authored scene shadows")
        data["scene_shadows"]={"strength":.66,"softness_texels":1.25,"tint_linear":[.52,.66,.85]}
        staged.append((ref,name,data))
    shutil.copytree(source,out)
    for ref,name,data in staged:
        write_json(out/name,data)
        ref["sha256"]=digest((out/name).read_bytes())
    write_json(out/"fate.project.json",project)
    if a.sunny_scene:
        # The scene has its own high daylight sun; the original signed key
        # remains the character key and is not overwritten.
        recipe["scene_key_light_overrides"]={data["id"]:[-.45,.83,-.33]
            for _,_,data in staged}
        write_json(out/r,recipe)


if __name__=="__main__":
    main()
