#!/usr/bin/env python3
"""Actual native project parser: signed second scene actor and reject unsafe bindings."""
import copy
import hashlib
import json
from pathlib import Path
import subprocess
import sys

def main():
    runtime, source = map(Path,sys.argv[1:3]);author=Path(sys.argv[3]) if len(sys.argv)>3 else None
    original=source.read_bytes()
    doc=json.loads(original)
    a=doc["character"]
    second={k:copy.deepcopy(a[k]) for k in ("asset_manifest","material_profile","motion") if k in a}
    second.update(binding="scene",position_meters=[.5,0,0])
    good=copy.deepcopy(doc)
    good["additional_actors"]=[{"id":"npc_1","yaw_degrees":90,"character":second}]
    def check(name,d,expect=None):
        file=source.parent/(name+".project.json")
        file.write_text(json.dumps(d,indent=2)+"\n")
        r=subprocess.run([str(runtime),"--check-project",str(file)],capture_output=True,text=True,timeout=30)
        if expect is None:
            assert r.returncode==0 and "Additional actor npc_1" in r.stdout,r.stdout+r.stderr
        else:
            assert r.returncode!=0 and expect in r.stderr,r.stdout+r.stderr
        print(name,"accepted" if expect is None else "rejected",flush=True)
    check("signed-actor-pair",good)
    cases=[
        ("pair-duplicate",lambda d:d["additional_actors"].append(copy.deepcopy(d["additional_actors"][0])),"one supported scene instance"),
        ("pair-invalid-id",lambda d:d["additional_actors"][0].update(id="primary"),"Invalid additional actor identity"),
        ("pair-second-player",lambda d:d["additional_actors"][0]["character"].update(binding="player"),"not a second player"),
        ("pair-unknown-route",lambda d:d["additional_actors"][0]["character"].update(route_goal_meters=[0,0,0]),"requires the one free navigator and locomotion"),
        ("pair-unknown-field",lambda d:d["additional_actors"][0]["character"].update(nonexistent_mode=True),"field not yet supported"),
        ("pair-invalid-yaw",lambda d:d["additional_actors"][0].update(yaw_degrees=181),"yaw outside"),
        ("pair-missing-primary",lambda d:d.pop("character"),"require a primary character"),
        ("pair-empty",lambda d:d.update(additional_actors=[]),"one supported scene instance"),
        ("pair-absolute",lambda d:d["additional_actors"][0]["character"].update(asset_manifest="/invalid"),"expected a relative path"),
    ]
    if "motion" in second:
        cases.append(("pair-motion-digest",lambda d:d["additional_actors"][0]["character"]["motion"].update(sha256="0"*64),"motion checksum mismatch"))
    for name,mutate,expect in cases:
        bad=copy.deepcopy(good);mutate(bad);check(name,bad,expect)
    assert source.read_bytes()==original
    if author:
        subprocess.run([str(author),str(source.parent/"signed-actor-pair.project.json")],check=True,timeout=60)
        assert source.read_bytes()==original
    print("original descriptor preserved",hashlib.sha256(original).hexdigest())
if __name__=="__main__":main()
