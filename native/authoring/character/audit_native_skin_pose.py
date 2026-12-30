"""Audit actual native Ozz-skinned B25 body pose dumps with Blender's BVH.

Run Blender background Python, not a Blender armature/pose approximation.
Native dump provides actual signed runtime vertices and geometric normal
transport. Only the original body primitive is examined; separate skirt,
hair, eye/face and outfit pieces are deliberately excluded. Nonadjacent means
no shared source vertex nor bind-space seam position within 1 micrometer.
Raw nonadjacent BVH pairs and confirmed noncoplanar penetration crossings
are reported separately; tangential/coplanar possibilities are not silently
called penetration. No automatic exemption for finger/arm contact.
"""
import argparse
from collections import Counter
from functools import lru_cache
import hashlib
import json
from pathlib import Path
import sys

from mathutils import Vector
from mathutils.bvhtree import BVHTree

WELD_EPS = 1e-6  # meters; expected glTF seam split positions
CROSS_EPS = 1e-6  # meters; separate robust crossing vs grazing/touch
BARY_EPS = 1e-6


def require(v, msg):
    if not v:
        raise RuntimeError(msg)


def digest(path):
    with path.open("rb") as data:
        return hashlib.file_digest(data, "sha256").hexdigest()


def interior(point, tri):
    a,b,c=tri
    v0=b-a;v1=c-a;v2=point-a
    d00=v0.dot(v0);d01=v0.dot(v1);d11=v1.dot(v1)
    d20=v2.dot(v0);d21=v2.dot(v1)
    denom=d00*d11-d01*d01
    if denom<=1e-20:return False
    v=(d11*d20-d01*d21)/denom;w=(d00*d21-d01*d20)/denom
    u=1-v-w
    return min(u,v,w)>BARY_EPS


def edge_penetrates(first, second):
    a,b,c=second
    n=(b-a).cross(c-a)
    if n.length<1e-10:return False
    n.normalize()
    for i in range(3):
        x,y=first[i],first[(i+1)%3]
        d0=(x-a).dot(n);d1=(y-a).dot(n)
        # Strict plane straddling and interior intersection avoids counting
        # shared-edge, tangent and coplanar contact as proven penetration.
        if (d0>CROSS_EPS and d1<-CROSS_EPS) or (d1>CROSS_EPS and d0<-CROSS_EPS):
            at=x+(y-x)*(d0/(d0-d1))
            if interior(at,second):return True
    return False


def proper_crossing(first, second):
    return edge_penetrates(first,second) or edge_penetrates(second,first)


def self_test():
    vec=lambda rows:tuple(Vector(p) for p in rows)
    a=vec(((-1,0,-1),(1,0,-1),(0,0,1)))
    b=vec(((0,-1,0),(0,1,0),(0,0,2)))
    coplanar=vec(((-.1,0,-.1),(.1,0,-.1),(0,0,.1)))
    tangent=vec(((0,0,1),(.1,.1,1),(0,.2,1.1)))
    require(proper_crossing(a,b),"missed strict penetration")
    require(not proper_crossing(a,coplanar),"coplanar called strict penetration")
    require(not proper_crossing(a,tangent),"tangent called strict penetration")


def load(path):
    d=json.loads(path.read_text())
    require(d["schema"]=="fate.native.original-skin-pose-audit.v1" and
            d["primitive"]=="Fate_BaseBody_v01" and len(d["samples"])==33,
            "expected actual original native Ozz body dump")
    require([s["index"] for s in d["samples"]]==list(range(33)),"wrong sampled Move phase sequence")
    require(all(abs(s["phase"]-s["index"]/32)<1e-7 for s in d["samples"]),"wrong sample timing")
    return d


def audit(d, adjacency=None):
    tris=[tuple(t) for t in d["triangles"]]
    rest=[Vector(p) for p in d["rest_positions"]]
    n=len(tris);flags=d["arm_flags"];regions=d["regions"]
    require(len(rest)==len(d["source_indices"]) and len(flags)==len(regions)==n,"bad native body stream")
    if adjacency is None:
        @lru_cache(maxsize=300000)
        def adjacency(a,b):
            x,y=tris[a],tris[b]
            if set(x)&set(y):return True
            return any((rest[i]-rest[j]).length_squared<=WELD_EPS**2 for i in x for j in y)
    rows=[]
    detailed=[]
    for s in d["samples"]:
        pos=[Vector(p) for p in s["positions"]]
        require(len(pos)==len(rest),"native posed stream count changed")
        tree=BVHTree.FromPolygons(pos,tris,all_triangles=True,epsilon=0)
        pairs=set()
        excluded=0
        for a,b in tree.overlap(tree):
            if a>=b:continue
            if adjacency(a,b):excluded+=1;continue
            pairs.add((a,b))
        arms={pair for pair in pairs if any(flags[i] for i in pair)}
        proper=set()
        for a,b in arms:
            if proper_crossing(tuple(pos[i] for i in tris[a]),tuple(pos[i] for i in tris[b])):
                proper.add((a,b))
        inversions={i for i in s["inverted"] if flags[i]}
        low_area={i for i in s["low_area"] if flags[i]}
        degenerate={i for i in s["zero_area"] if flags[i]}
        invalid={i for i in s["invalid_reference"] if flags[i]}
        categories=lambda ids:dict(Counter("/".join(sorted((regions[a],regions[b]))) for a,b in ids))
        row={"index":s["index"],"phase":s["phase"],"adjacent_or_welded_excluded":excluded,
             "nonadjacent_all_body_pairs":len(pairs),"nonadjacent_arm_pairs":len(arms),
             "confirmed_arm_penetration_pairs":len(proper),
             "unconfirmed_touch_or_coplanar_arm_pairs":len(arms-proper),
             "inverse_arm_triangles":len(inversions),"low_area_arm_triangles":len(low_area),
             "degenerate_arm_triangles":len(degenerate),"invalid_transport_arm_triangles":len(invalid),
             "min_transported_geometric_arm_normal_dot":s["min_arm_normal_dot"],
             "arm_overlap_regions":categories(arms),"confirmed_penetration_regions":categories(proper),
             "inversion_regions":dict(Counter(regions[i] for i in inversions))}
        rows.append(row)
        detailed.append((arms,proper,inversions,low_area,degenerate,invalid))
    return rows,detailed,adjacency


def maximum(rows,key):return max(row[key] for row in rows)


def classify(rows,detail,baseline,regions):
    diffs=[]
    for row,now,old in zip(rows,detail,baseline):
        names=("new_nonadjacent_arm_pairs","new_confirmed_arm_penetration_pairs","new_inverse_arm_triangles",
               "new_low_area_arm_triangles","new_degenerate_arm_triangles","new_invalid_transport_arm_triangles")
        evidence={key:len(n-o) for key,n,o in zip(names,now,old)}
        evidence["new_confirmed_penetration_regions"]=dict(Counter("/".join(sorted((regions[a],regions[b]))) for a,b in now[1]-old[1]))
        evidence["new_inverse_regions"]=dict(Counter(regions[i] for i in now[2]-old[2]))
        evidence["phase"]=row["phase"]
        diffs.append(evidence)
    hard=("confirmed_arm_penetration_pairs","inverse_arm_triangles","low_area_arm_triangles",
          "degenerate_arm_triangles","invalid_transport_arm_triangles")
    return {"absolute_no_confirmed_arm_geometry_defect":all(maximum(rows,k)==0 for k in hard),
            "no_new_confirmed_arm_geometry_defect":all(all(d[k]==0 for k in
              ("new_confirmed_arm_penetration_pairs","new_inverse_arm_triangles","new_low_area_arm_triangles",
               "new_degenerate_arm_triangles","new_invalid_transport_arm_triangles")) for d in diffs),
            "maxima":{k:maximum(rows,k) for k in
              ("nonadjacent_all_body_pairs","nonadjacent_arm_pairs","confirmed_arm_penetration_pairs",
               "unconfirmed_touch_or_coplanar_arm_pairs","inverse_arm_triangles","low_area_arm_triangles",
               "degenerate_arm_triangles","invalid_transport_arm_triangles")},
            "max_new_confirmed_arm_penetration_pairs":maximum(diffs,"new_confirmed_arm_penetration_pairs"),
            "max_new_inverse_arm_triangles":maximum(diffs,"new_inverse_arm_triangles"),
            "samples":rows,"same_phase_differences":diffs}


def run(a):
    self_test()
    require(not a.output.exists(),"receipt must be new")
    base=load(a.baseline)
    rows,details,adj=audit(base)
    variants={"baseline":classify(rows,details,details,base["regions"])}
    signed={"baseline":{"project_sha256":base["project_sha256"],"motion_sha256":base["signed_move_sha256"]}}
    shared=("character_sha256","material_sha256","primitive","duration_seconds","source_indices",
            "rest_positions","triangles","regions","arm_flags","rest_degenerate")
    for label,path in (("v1",a.v1),("v2",a.v2)):
        data=load(path)
        require(all(data[k]==base[k] for k in shared),f"{label}: signed body geometry contract differs")
        require(data["signed_move_sha256"]!=base["signed_move_sha256"],f"{label}: expected distinct signed Move")
        signed[label]={"project_sha256":data["project_sha256"],"motion_sha256":data["signed_move_sha256"]}
        r,detail,_=audit(data,adj)
        variants[label]=classify(r,detail,details,base["regions"])
    result={"actual_signed_character_sha256":base["character_sha256"],"signed_variant_inputs":signed,
            "native_pose_dump_sha256":{name:digest(path) for name,path in
                  (("baseline",a.baseline),("v1",a.v1),("v2",a.v2))},
            "source":"actual native Ozz / SkinPosition, 33 pure Move samples (authored key and midpoint)",
            "body_vertices":len(base["rest_positions"]),"body_triangles":len(base["triangles"]),
            "arm_influenced_triangles":sum(base["arm_flags"]),
            "rest_degenerate_triangles":len(base["rest_degenerate"]),
            "adjacency_weld_tolerance_m":WELD_EPS,"proper_crossing_tolerance_m":CROSS_EPS,
            "variants":variants,"artist_approved":False,
            "scope":"body primitive geometry only; not shaded pixel or garment surface acceptance"}
    a.output.write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps({name:{k:v for k,v in info.items() if k not in ("samples","same_phase_differences")}
                      for name,info in variants.items()},indent=2))
    if a.require_no_new_defects:
        require(all(variants[n]["no_new_confirmed_arm_geometry_defect"] for n in ("v1","v2")),
                "new confirmed native arm geometry defect")
    if a.require_absolute_valid:
        require(all(variants[n]["absolute_no_confirmed_arm_geometry_defect"] for n in ("baseline","v1","v2")),
                "confirmed native arm geometry defect")


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline",type=Path)
    parser.add_argument("v1",type=Path)
    parser.add_argument("v2",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--require-no-new-defects",action="store_true",
                        help="fail acceptance if either candidate has new confirmed penetration, inversion or degenerate arm geometry")
    parser.add_argument("--require-absolute-valid",action="store_true",help="fail if any variant has an absolute confirmed arm geometry defect")
    args=parser.parse_args(sys.argv[sys.argv.index("--")+1:])
    run(args)
