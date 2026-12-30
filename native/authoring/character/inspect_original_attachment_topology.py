#!/usr/bin/env python3
"""Read-only exact-position topology inspection for old head/neck/body seams.

This is not an admission gate and does not infer welds from spatial proximity.
Its output illustrates old intersecting shells, separately from the existing
strict old-topology contact receipt. No new topology or rig is authored here.
"""
import argparse
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path

from preflight_original_dcc_glb import GLB

ROLES=("Fate_Head_Base_v01","Fate_Neck_Interface_v01","Fate_BaseBody_v01")


def acc(g,i):
    q=g.doc["accessors"][i]
    return list(g.accessor(i,q["type"],[q["componentType"]],morph="sparse" in q)[2])


def inspect_role(g,name):
    nodes=[n for n in g.doc["nodes"] if n.get("name")==name]
    if len(nodes)!=1:raise ValueError("ambiguous role "+name)
    n=nodes[0];m=g.doc["meshes"][n["mesh"]]
    if len(m["primitives"])!=1:raise ValueError("expected single old source primitive "+name)
    p=m["primitives"][0];a=p["attributes"]
    pos=acc(g,a["POSITION"]);ind=[r[0] for r in acc(g,p["indices"])]
    if len(ind)%3:raise ValueError("nontriangular index stream")
    # Exact source positions only expose glTF attribute seam splits. This
    # is a diagnostic of the old asset, not a candidate seam identity map.
    coords=list(dict.fromkeys(pos));ids={v:i for i,v in enumerate(coords)}
    ref=[ids[r] for r in pos]
    faces=[tuple(ref[i] for i in ind[j:j+3]) for j in range(0,len(ind),3)]
    edges=defaultdict(list)
    for t in faces:
        for x,y in zip(t,t[1:]+t[:1]):edges[tuple(sorted((x,y)))].append((x,y))
    adj=defaultdict(set)
    for (x,y),uses in edges.items():
        if len(uses)==1:adj[x].add(y);adj[y].add(x)
    # Preserve each boundary component and local valence rather than assume
    # that every open edge belongs to a legitimate eye aperture.
    loops=[];todo=set(adj)
    while todo:
        stack=[min(todo)];todo.remove(stack[0]);seen=set(stack)
        while stack:
            for u in adj[stack.pop()]:
                if u not in seen:seen.add(u);todo.discard(u);stack.append(u)
        points=[coords[i] for i in seen]
        loops.append({"unique_points":len(seen),"boundary_vertex_valence":dict(Counter(len(adj[i]) for i in seen)),
                      "bounds_xyz_m":[[min(x[k] for x in points),max(x[k] for x in points)] for k in range(3)]})
    js=acc(g,a["JOINTS_0"]);ws=acc(g,a["WEIGHTS_0"])
    names=[g.doc["nodes"][i]["name"] for i in g.doc["skins"][n["skin"]]["joints"]]
    zones=[(1.35,1.353),(1.451,1.453)] if "Neck" in name else [(1.4,1.46)]
    weights=[]
    for lo,hi in zones:
        profile=Counter(tuple((names[j],w) for j,w in zip(js[i],ws[i]) if w>0) for i,q in enumerate(pos) if lo<=q[1]<=hi)
        weights.append({"position_y_range_m":[lo,hi],"source_rows":sum(profile.values()),
                        "profiles":[{"joint_weights":list(k),"rows":v} for k,v in sorted(profile.items())]})
    return {"glb_source_rows":len(pos),"unique_exact_position_rows":len(coords),"faces":len(faces),
            "edge_incidence":dict(Counter(map(len,edges.values()))),
            "same_winding_two_face_edges":sum(len(v)==2 and v[0]==v[1] for v in edges.values()),
            "zero_distinct_vertex_faces":sum(len(set(t))<3 for t in faces),
            "boundary_components":loops,"attachment_region_joint_weight_profiles":weights},set(coords)


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("source",type=Path);p.add_argument("output",type=Path)
    a=p.parse_args()
    raw=a.source.read_bytes();g=GLB(raw);roles={};points={}
    for name in ROLES:roles[name],points[name]=inspect_role(g,name)
    joins={}
    for x,y in zip(ROLES,ROLES[1:]):
        joins[x+"|"+y]={"exact_shared_positions":len(points[x]&points[y]),
            "rounded_1um_coordinate_matches":len({tuple(round(q,6) for q in v) for v in points[x]}&
                                                {tuple(round(q,6) for q in v) for v in points[y]})}
    result={"schema":"fate.original-attachment-topology-observation.v1","source_sha256":hashlib.sha256(raw).hexdigest(),
            "scope":"exact-position old source topology observation; not candidate seam admission or geometric collision clearance",
            "roles":roles,"cross_role_positions":joins,"signed_runtime":False,"artist_approved":False}
    with a.output.open("x") as f:json.dump(result,f,indent=2);f.write("\n")
    print(json.dumps(result,indent=2))


if __name__=="__main__":main()
