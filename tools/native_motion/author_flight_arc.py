#!/usr/bin/env python3
"""Derive a sibling native Project with support-protected visual flight arcs.

This modifies only the existing visual root curve, not physics, root movement,
motion tracks, rig, or authored support. A candidate still needs native acceptance.
"""
import argparse
import copy
import json
from pathlib import Path
from retime_swing_phase import canonical, number, sha


def derive_curve(curve, supports, intervals, amplitude):
    amplitude = number(amplitude)
    if not 0 < amplitude <= .025:
        raise ValueError("Flight amplitude must be within (0, 0.025] metres")
    if not isinstance(curve, list) or not 2 <= len(curve) <= 32:
        raise ValueError("Invalid native root curve")
    if any(not isinstance(k, list) or len(k) != 2 for k in curve):
        raise ValueError("Invalid root curve key")
    validated = [(number(k[0]), number(k[1])) for k in curve]
    if validated[0][0] != 0 or validated[-1][0] != 1 or validated[0][1] != validated[-1][1]:
        raise ValueError("A closed native root curve is required")
    if any(not 0 <= x <= 1 or abs(y) > .25 for x, y in validated) or any(a[0] >= b[0] for a,b in zip(validated,validated[1:])):
        raise ValueError("Invalid root curve bounds or timing")
    if len(supports) != 2:
        raise ValueError("Both authored support windows are required")
    protected = []
    for support in supports:
        if not isinstance(support, list) or len(support) != 3:
            raise ValueError("Invalid stance phase/fade")
        start, end, margin = map(number, support)
        if not 0 <= start < end <= 1 or not 0 <= margin <= .5:
            raise ValueError("Invalid stance interval")
        protected.append((max(0,start-margin),min(1,end+margin)))
    if not intervals or len(intervals) > 4:
        raise ValueError("One to four explicitly authored air intervals required")
    additions, used = [], []
    for row in intervals:
        if not isinstance(row, (list,tuple)) or len(row) != 3:
            raise ValueError("Interval must specify begin, end, 2 or 3 keys")
        a,b,n = map(number,row)
        if not 0 <= a < b <= 1 or n not in (2,3):
            raise ValueError("Invalid flight interval")
        if any(a < hi and b > lo for lo,hi in protected+used):
            raise ValueError("Flight interval intersects protection or another arc")
        if (a,0) not in validated or (b,0) not in validated or any(a<x<b for x,y in validated):
            raise ValueError("Flight interval must be an original flat zero segment")
        used.append((a,b))
        shape=((1/3,1.),(2/3,1.)) if n==2 else ((.25,.5),(.5,1.),(.75,.5))
        additions.extend([[round(a+(b-a)*t,7),amplitude*v] for t,v in shape])
    result=sorted(copy.deepcopy(curve)+additions)
    if len(result)>32 or any(a[0]>=b[0] for a,b in zip(result,result[1:])):
        raise ValueError("Native 32-key limit or duplicate phase")
    return result


def author(source, output, intervals, amplitude):
    source=Path(source).resolve(strict=True);output=Path(output).resolve()
    if output.parent!=source.parent or output==source or output.exists() or not output.name.endswith(".project.json"):
        raise ValueError("New sibling Project descriptor required")
    raw=source.read_bytes();doc=json.loads(raw);candidate=copy.deepcopy(doc)
    loc=candidate["character"]["locomotion"]
    signed=loc["move"];move=(source.parent/signed["path"]).resolve(strict=True)
    if not move.is_relative_to(source.parent) or sha(move.read_bytes())!=signed["sha256"]:
        raise ValueError("Verified project-local signed move is required")
    orig=loc["move_visual_root_y_curve"]
    supports=[loc["walk_support"][side]["phase"] for side in ("left","right")]
    result=derive_curve(orig,supports,intervals,amplitude)
    loc["move_visual_root_y_curve"]=result
    payload=canonical(candidate)
    if source.read_bytes()!=raw or sha(move.read_bytes())!=signed["sha256"]:
        raise ValueError("Source changed during authoring")
    with output.open("xb") as f:f.write(payload)
    return {"source_sha256":sha(raw),"candidate_sha256":sha(payload),"arc_amplitude_m":amplitude,
            "new_keys":len(result)-len(orig),"all_other_project_fields_exact":True,
            "stance_and_margin_curve_exact":True,"actual_acceptance_pending":True}


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("source",type=Path);ap.add_argument("output",type=Path)
    ap.add_argument("--interval",nargs=3,action="append",type=float,required=True,metavar=("BEGIN","END","KEYS"))
    ap.add_argument("--amplitude",required=True,type=float)
    a=ap.parse_args();print(json.dumps(author(a.source,a.output,a.interval,a.amplitude),indent=2))

if __name__=="__main__":main()
