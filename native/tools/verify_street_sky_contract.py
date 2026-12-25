#!/usr/bin/env python3
"""Rehearse native loader's singleton, collision and on-disk ownership gates."""
import argparse
from tempfile import TemporaryDirectory
import json
from pathlib import Path
import shutil
import subprocess

from author_street_day_sky import ASSET_ID


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("runtime",type=Path)
    p.add_argument("project",type=Path)
    a=p.parse_args()
    runtime,path=(x.resolve(strict=True) for x in (a.runtime,a.project))
    descriptor=json.loads(path.read_bytes())
    recipe_path=path.parent/descriptor["recipe"]
    raw=recipe_path.read_bytes()
    tests={"collidable":"A scene may have one visual-only presentation background.",
           "duplicate":"A scene may have one visual-only presentation background.",
           "untyped":"type_error"}
    with TemporaryDirectory(prefix="fate-sky-negatives-") as root:
        copy=Path(root)/"project"
        shutil.copytree(path.parent,copy)
        for variant,expected in tests.items():
            recipe=json.loads(raw)
            sky,=[i for i in recipe["static_instances"] if i["id"]==ASSET_ID]
            if variant=="collidable":
                sky["collision_mode"]="mesh"
            elif variant=="duplicate":
                recipe["static_instances"].append(dict(sky,id=ASSET_ID+"-duplicate"))
            else:
                sky["presentation_background"]="yes"
            (copy/recipe_path.name).write_text(json.dumps(recipe),encoding="utf-8")
            r=subprocess.run([runtime,"--smoke-project-headless",copy/path.name],
                             capture_output=True,text=True,timeout=30,check=False)
            if not r.returncode or expected not in r.stdout+r.stderr:
                raise RuntimeError((variant,r.returncode,r.stdout,r.stderr))
            print(f"{variant}: rejected")
    if recipe_path.read_bytes()!=raw:
        raise RuntimeError("Valid signed project changed during read-only verification")


if __name__=="__main__":
    main()
