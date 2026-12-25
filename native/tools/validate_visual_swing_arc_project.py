#!/usr/bin/env python3
"""Validate the project authoring boundary of the post-support swing arc."""
import argparse
import copy
import json
from pathlib import Path
import subprocess


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("runtime",type=Path);p.add_argument("project",type=Path);p.add_argument("receipt",type=Path)
    args=p.parse_args();runtime=args.runtime.resolve();source=args.project.resolve()
    data=source.read_bytes();project=json.loads(data)
    def check(path):
        return subprocess.run([runtime,"--check-project",path],
                              stdout=subprocess.PIPE,stderr=subprocess.STDOUT,text=True)
    valid=check(source)
    if valid.returncode:
        raise ValueError("Valid visual swing arc rejected: "+valid.stdout)
    def modify(field,value):
        def f(d):d["character"]["locomotion"]["move_visual_swing_arc"][field]=value
        return f
    def remove_support(d):del d["character"]["locomotion"]["walk_support"]
    def remove_cadence(d):d["character"]["presentation_pose_hz"]=0
    edits={"boolean":modify("onset_degrees",True),"cap_large":modify("cap_degrees",100),
           "reversed":modify("cap_degrees",30),"unknown":modify("unknown",1),
           "support_missing":remove_support,"cadence_missing":remove_cadence}
    receipts={}
    for name,change in edits.items():
        d=copy.deepcopy(project);change(d)
        path=source.with_name("visual-swing-invalid-"+name+".project.json")
        with path.open("x") as out:json.dump(d,out,indent=2)
        try:
            result=check(path);receipts[name]=dict(exit=result.returncode,output=result.stdout)
            if result.returncode==0:
                raise ValueError(name+" accepted invalid project")
        finally:path.unlink()
    assert source.read_bytes()==data
    args.receipt.write_text(json.dumps(dict(valid=valid.stdout,rejected=receipts,source_unchanged=True),indent=2)+"\n")
    print("Valid visual swing arc and six rejected malformed project variants")

if __name__=="__main__":main()
