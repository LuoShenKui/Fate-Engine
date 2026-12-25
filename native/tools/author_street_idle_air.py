#!/usr/bin/env python3
"""Replace the street placeholder Idle/Air with pinned CC0 authored rotations.

The source model, lighting, scene, original Walk and Sprint are immutable.
Jolt still owns root movement and the editor's existing motion slots own clips.
"""
import argparse
from copy import deepcopy
import hashlib
import json
from pathlib import Path
import shutil
import sys

sys.path.insert(0,str(Path(__file__).resolve().parents[2]/"tools/native_motion"))
from retarget_mesh2motion_walk import (SOURCE_CLIPS, SHINO_SHA, read_pinned, transfer)
from author_street_shop_rows import write_json

SOURCE_REVISION = "342da14956893dab0d2a4687588c2ce09f423e01"
def digest(raw):
    return hashlib.sha256(raw).hexdigest()

def author(source, out, idle, air, decoder):
    source=source.resolve(strict=True)
    out=out.resolve()
    if out.exists() or out.is_relative_to(source):
        raise ValueError("A new external project directory is required")
    project=json.loads((source/"fate.project.json").read_bytes())
    character=project["character"]
    manifest=(source/character["asset_manifest"]).resolve(strict=True)
    if not manifest.is_relative_to(source):
        raise ValueError("Character manifest outside project")
    target,_=read_pinned(manifest.with_name("character.glb"),SHINO_SHA)
    motion=character["locomotion"]
    original=deepcopy(project)
    old={}
    for role in ("idle","air","move"):
        entry=motion[role]
        relative=Path(entry["path"])
        if relative.is_absolute() or ".." in relative.parts:
            raise ValueError("Motion must use a project-relative path")
        path=(source/relative).resolve(strict=True)
        if not path.is_relative_to(source) or digest(path.read_bytes())!=entry["sha256"]:
            raise ValueError("Unsound existing motion reference")
        old[role]=path.read_bytes()
    if len({motion[role]["path"] for role in old})!=3:
        raise ValueError("Motion slots must be distinct files")
    if old["idle"]!=old["air"]:
        raise ValueError("Only replace the known duplicate placeholder pair")
    outputs={}
    for role,clip,path in (("idle","idle-subtle",idle),("air","jump-air",air)):
        document,binary=read_pinned(path,SOURCE_CLIPS[clip])
        result=transfer(document,target,binary,decoder)
        if len(result["tracks"])!=22 or result["duration_seconds"]<1:
            raise ValueError("Incomplete authored clip")
        if sum(len(t["rotation_xyzw"])>1 for t in result["tracks"])<10:
            raise ValueError("Not an animated humanoid clip")
        data=(json.dumps(result,separators=(",",":"),allow_nan=False)+"\n").encode()
        outputs[role]=data
        motion[role]["sha256"]=digest(data)
    if outputs["idle"]==outputs["air"] or any(raw in old.values() for raw in outputs.values()):
        raise ValueError("Idle and Air must be independent authored motions")
    shutil.copytree(source,out)
    for role,raw in outputs.items():
        (out/motion[role]["path"]).write_bytes(raw)
    write_json(out/"fate.project.json",project)
    expected={Path("fate.project.json"),*(Path(motion[role]["path"]) for role in outputs)}
    changed={p.relative_to(source) for p in source.rglob("*") if p.is_file() and
             p.read_bytes()!=(out/p.relative_to(source)).read_bytes()}
    if changed!=expected:
        raise ValueError(f"Unexpected street asset changes: {changed}")
    print(json.dumps({"source_revision":SOURCE_REVISION,"changed":sorted(map(str,changed)),
                      "idle_sha256":motion["idle"]["sha256"],"air_sha256":motion["air"]["sha256"],
                      "walk_sha256":motion["move"]["sha256"],
                      "sprint_sha256":original["character"]["sprint"]["motion"]["sha256"]},indent=2))

if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    for name in ("source","out","idle_glb","air_glb","meshopt_library"):
        parser.add_argument(name,type=Path)
    args=parser.parse_args()
    try:
        author(args.source,args.out,args.idle_glb,args.air_glb,args.meshopt_library)
    except (ValueError,KeyError,OSError) as exc:
        parser.exit(2,f"Street motion authoring failed: {exc}\n")
