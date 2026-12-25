#!/usr/bin/env python3
"""Derive ankle-local authored contact from actual native published sole vertices."""
import argparse
import hashlib
import json
import math
from pathlib import Path
import numpy as np
from review_street_character_motion import rows,mesh_rig,require

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("project",type=Path)
    p.add_argument("log",type=Path)
    p.add_argument("receipt",type=Path)
    a=p.parse_args()
    descriptor=json.loads(a.project.read_text())
    nodes,_,_,_=mesh_rig(a.project)
    _,d=rows(a.log)
    source=descriptor["character"]["locomotion"]["walk_support"]
    values={}
    for side,start in (("left",10),("right",16)):
        name=source[side]["nodes"][2]
        found=[i for i,n in enumerate(nodes) if n.get("name")==name]
        require(len(found)==1,"Missing or ambiguous authored ankle "+name)
        ix=found[0];points=[]
        for i,r in d["Sole"].items():
            m=list(map(float,r));c,s=math.cos(m[3]),math.sin(m[3])
            yaw=np.array([[c,0,-s],[0,1,0],[s,0,c]])
            toe=np.array(m[start:start+3]);local_model=yaw.T@(toe-np.array(m[4:7]))
            x=np.array(list(map(float,d["StreetSecondaryNode"][(i,ix)]))).reshape(4,4).T
            points.append(np.linalg.solve(x[:3,:3],local_model-x[:3,3]))
        points=np.array(points);representative=np.median(points,axis=0)
        error=np.linalg.norm(points-representative,axis=1).max()
        require(np.isfinite(points).all() and error<=.001 and np.linalg.norm(representative)<=.4,
                "Sole point is not a stable bounded ankle-local vertex; do not author an inferred contact")
        values[side]={"ankle":name,"contact_offset_m":representative.round(8).tolist(),
                      "native_frames":len(points),"max_local_residual_mm":float(error*1000)}
    def digest(path):
        with path.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
    result=dict(project_sha256=digest(a.project),trace_sha256=digest(a.log),points=values,
                method="actual submitted world sole vertices inverted by the same submitted ankle and actor transforms",
                automatic_acceptance=False)
    a.receipt.write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps(result,indent=2))
if __name__=="__main__":main()
