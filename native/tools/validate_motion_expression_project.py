#!/usr/bin/env python3
"""Validate signed native expression-state projects, with mutation-negative controls."""
import argparse
import copy
import json
from pathlib import Path
import subprocess
import tempfile

def run(runtime,project):
    return subprocess.run([str(runtime),"--check-project",str(project)],capture_output=True,text=True,timeout=60)
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime",type=Path); parser.add_argument("project",type=Path)
    args=parser.parse_args()
    runtime,project=args.runtime.resolve(),args.project.resolve()
    base=json.loads(project.read_text())
    def facial(p):return p["character"]["facial_presentation"]
    assert run(runtime,project).returncode==0,"Valid motion expressions rejected"
    def missing_motion(p):p["character"].pop("locomotion")
    def no_sprint(p):p["character"]["sprint"].pop("motion")
    def unknown_state(p):facial(p)["motion_expressions"]["dance"]={"id":"joy","weight":.2}
    def missing_group(p):facial(p)["motion_expressions"]["moving"]["id"]="not-an-expression"
    def out_of_bounds(p):facial(p)["motion_expressions"]["moving"]["weight"]=2
    def bool_strength(p):facial(p)["motion_expressions"]["moving"]["weight"]=True
    def blink_as_state(p):facial(p)["motion_expressions"]["moving"]["id"]="blink"
    def wrong_subset(p):facial(p)["motion_expressions"]["moving"]["preserve_expression"]="joy"
    def missing_base(p):facial(p).pop("expression")
    def empty_states(p):facial(p)["motion_expressions"]={}
    def non_player(p):p["character"]["binding"]="scene"
    cases=[("missing movement",missing_motion),("sprint without authored clip",no_sprint),
           ("unknown state",unknown_state),("unknown group",missing_group),("weight range",out_of_bounds),
           ("boolean weight",bool_strength),("blink used as state",blink_as_state),("invalid preserve",wrong_subset),
           ("missing base",missing_base),("empty map",empty_states),("non-player",non_player)]
    original=project.read_bytes()
    for label,mutate in cases:
        obj=copy.deepcopy(base);mutate(obj)
        with tempfile.NamedTemporaryFile(mode="w",suffix=".project.json",dir=project.parent,delete=False) as tmp:
            json.dump(obj,tmp);path=Path(tmp.name)
        try:
            result=run(runtime,path)
            assert result.returncode!=0,(label,result.stdout,result.stderr)
            print(label+": rejected")
        finally:path.unlink()
    assert project.read_bytes()==original
    print("Valid native project accepted; "+str(len(cases))+" malformed variants rejected; source untouched.")
if __name__=="__main__":main()
