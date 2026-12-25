#!/usr/bin/env python3
"""Author paired, signed, independent actor and street lighting palettes."""
import argparse
import json
from pathlib import Path
import shutil

from author_street_shop_rows import digest, write_json

def shadow(strength, softness, tint):
    return dict(strength=strength, softness_texels=softness, tint_linear=tint, actor_cast=True)

# Scene hues do not write to character material data. Mild multipliers are
# linear; sky is unlit and intentionally has its own palette.
SCENE_MOODS = {
    "sunny-afternoon": dict(key=[-.45,.83,-.33],environment_tint_linear=[1.07,1.03,.93],
      sky_tint_linear=[1.00,1.03,1.12],shadows=shadow(.58,1.1,[.55,.69,.89])),
    "sunset-backlight": dict(key=[.82,.34,-.46],environment_tint_linear=[1.18,.88,.69],
      sky_tint_linear=[2.0,.55,.27],shadows=shadow(.74,1.6,[.47,.51,.78])),
    "oppressive-overcast": dict(key=[-.15,.96,.23],environment_tint_linear=[.87,.96,1.04],
      sky_tint_linear=[1.83,.76,.50],shadows=shadow(.24,2.8,[.72,.80,.89])),
    "extreme-dramatic": dict(key=[-.79,.36,.49],environment_tint_linear=[1.09,.81,1.02],
      sky_tint_linear=[1.15,.42,.93],shadows=shadow(.87,.85,[.39,.35,.68])),
}
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source",type=Path)
    parser.add_argument("out",type=Path)
    a=parser.parse_args()
    source,out=a.source.resolve(strict=True),a.out.resolve()
    if out.exists() or out.is_relative_to(source): parser.error("new separate project directory required")
    project=json.loads((source/"fate.project.json").read_bytes())
    staged=[]
    for ref in project["fidelity"]["presets"]:
        name=Path(ref["path"])
        if name.is_absolute() or ".." in name.parts: parser.error("preset must reside within project")
        raw=(source/name).read_bytes()
        if digest(raw)!=ref["sha256"]: parser.error("preset digest mismatch")
        p=json.loads(raw)
        if not p.get("scene_shadows",{}).get("actor_cast") or "scene_moods" in p:
            parser.error("expected prior actor-cast baseline")
        staged.append((ref,name,p))
    template=next(p["actor_moods"] for _,_,p in staged if p["id"]=="bishoujo")
    if {m["id"] for m in template}!=set(SCENE_MOODS): parser.error("unexpected actor mood IDs")
    shutil.copytree(source,out)
    for ref,name,p in staged:
        p.setdefault("actor_moods",template)
        if {m["id"] for m in p["actor_moods"]}!=set(SCENE_MOODS): parser.error("unexpected style mood IDs")
        p["scene_moods"]=SCENE_MOODS
        write_json(out/name,p)
        ref["sha256"]=digest((out/name).read_bytes())
    write_json(out/"fate.project.json",project)

if __name__=="__main__":
    main()
