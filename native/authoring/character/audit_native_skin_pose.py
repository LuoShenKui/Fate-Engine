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


def audit(d, adjacency=None, include_all_body=False):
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
        checked_crossings=set()
        for a,b in (pairs if include_all_body else arms):
            if proper_crossing(tuple(pos[i] for i in tris[a]),tuple(pos[i] for i in tris[b])):
                checked_crossings.add((a,b))
        proper=checked_crossings&arms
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
        if include_all_body:
            row.update({"confirmed_all_body_penetration_pairs":len(checked_crossings),
                        "unconfirmed_touch_or_coplanar_all_body_pairs":len(pairs-checked_crossings),
                        "inverse_all_body_triangles":len(s["inverted"]),
                        "low_area_all_body_triangles":len(s["low_area"]),
                        "degenerate_all_body_triangles":len(s["zero_area"]),
                        "invalid_transport_all_body_triangles":len(s["invalid_reference"]),
                        "inverse_nonarm_triangles":len(s["inverted"])-len(inversions)})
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


def whole_body_summary(rows,d,baseline=None):
    hard=("confirmed_all_body_penetration_pairs","inverse_all_body_triangles",
          "low_area_all_body_triangles","degenerate_all_body_triangles","invalid_transport_all_body_triangles")
    maxima={key:maximum(rows,key) for key in (*hard,"inverse_nonarm_triangles")}
    result={"maxima":maxima,"absolute_defect_free":all(maxima[key]==0 for key in hard) and not d["rest_degenerate"]}
    if baseline is not None:
        flag=d["arm_flags"]
        exact=[]
        new=[]
        for sample,old in zip(d["samples"],baseline["samples"]):
            now_ids={i for i in sample["inverted"] if not flag[i]}
            old_ids={i for i in old["inverted"] if not flag[i]}
            exact.append(now_ids==old_ids)
            new.append(len(now_ids-old_ids))
        result["nonarm_inverse_face_sets_byte_equivalent_all_phases"]=all(exact)
        result["max_new_nonarm_inverse_faces_same_phase"]=max(new)
    return result


def run(a):
    self_test()
    require(not a.output.exists(),"receipt must be new")
    base=load(a.baseline)
    require(not a.require_all_body_valid or a.review_all_body,"strict whole-body option needs --review-all-body")
    rows,details,adj=audit(base,include_all_body=a.review_all_body)
    variants={"baseline":classify(rows,details,details,base["regions"])}
    if a.review_all_body:variants["baseline"]["whole_body_diagnostic"]=whole_body_summary(rows,base,base)
    signed={"baseline":{"project_sha256":base["project_sha256"],"motion_sha256":base["signed_move_sha256"]}}
    shared=("character_sha256","material_sha256","primitive","duration_seconds","source_indices",
            "rest_positions","triangles","regions","arm_flags","rest_degenerate")
    for label,path in (("v1",a.v1),("v2",a.v2)):
        data=load(path)
        require(all(data[k]==base[k] for k in shared),f"{label}: signed body geometry contract differs")
        require(data["signed_move_sha256"]!=base["signed_move_sha256"],f"{label}: expected distinct signed Move")
        signed[label]={"project_sha256":data["project_sha256"],"motion_sha256":data["signed_move_sha256"]}
        r,detail,_=audit(data,adj,include_all_body=a.review_all_body)
        variants[label]=classify(r,detail,details,base["regions"])
        if a.review_all_body:variants[label]["whole_body_diagnostic"]=whole_body_summary(r,data,base)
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
    if a.require_all_body_valid:
        require(all(variants[n]["whole_body_diagnostic"]["absolute_defect_free"] for n in ("baseline","v1","v2")),
                "confirmed native full-body geometry defect")


def run_single(a):
    self_test()
    require(not a.output.exists(),"receipt must be new")
    d=load(a.dump)
    rows,details,_=audit(d,include_all_body=True)
    assessed=classify(rows,details,details,d["regions"])
    whole=whole_body_summary(rows,d)
    all_body_max=whole["maxima"]
    all_body_valid=whole["absolute_defect_free"]
    result={"actual_signed_character_sha256":d["character_sha256"],
            "signed_project_sha256":d["project_sha256"],"signed_move_sha256":d["signed_move_sha256"],
            "native_pose_dump_sha256":digest(a.dump),
            "source":"actual native Ozz / SkinPosition, 33 pure Move samples (authored key and midpoint)",
            "body_vertices":len(d["rest_positions"]),"body_triangles":len(d["triangles"]),
            "arm_influenced_triangles":sum(d["arm_flags"]),"rest_degenerate_triangles":len(d["rest_degenerate"]),
            "adjacency_weld_tolerance_m":WELD_EPS,"proper_crossing_tolerance_m":CROSS_EPS,
            "absolute_arm_geometry":assessed,"all_body_diagnostic_maxima":all_body_max,
            "absolute_all_body_geometry_defect_free":all_body_valid,"artist_approved":False,
            "scope":"single signed topology body primitive geometry; explicit arm and all-body diagnostic separated; no old topology face-ID comparison"}
    a.output.write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps({"arm":{k:v for k,v in assessed.items() if k not in ("samples","same_phase_differences")},
                      "all_body_diagnostic_maxima":all_body_max,"absolute_all_body_geometry_defect_free":all_body_valid},indent=2))
    if a.require_arm_valid:
        require(assessed["absolute_no_confirmed_arm_geometry_defect"],"confirmed native arm geometry defect")
    if a.require_all_body_valid:require(all_body_valid,"confirmed native full-body geometry defect")


PRESENTED_FRAMES=(0,1,10,11,12,13,14,15,16,26,40,49,60,71,82,105,132,143,144,145,146,147,148,155,167)


def run_presented(a):
    """Distinct actual 168-tick renderer presentation gate, never pure Move."""
    import math
    self_test()
    require(not a.output.exists(),"receipt must be new")
    d=json.loads(a.dump.read_text())
    require(d["schema"]=="fate.native.original-presented-body-audit.v1" and
            d["primitive"]=="Fate_BaseBody_v01" and d["submitted_frames"]==168 and
            d["pose_source"]=="actual CharacterGpu published matrices / same renderer CPU skin position path" and
            d["phase_semantics"]=="logical_frame / 167; NOT authored Move phase",
            "expected actual final native presented body renderer snapshot")
    samples=d["samples"]
    require(tuple(s["logical_frame"] for s in samples)==PRESENTED_FRAMES,
            "missing or rearranged start/move/stop samples")
    finite=lambda values: all(type(x) in (int,float) and math.isfinite(x) for x in values)
    require(all(type(d[k]) is str and len(d[k])==64 and all(c in "0123456789abcdef" for c in d[k])
                for k in ("character_sha256","material_sha256","project_sha256","signed_move_sha256")),"missing signed input identity")
    node_count=len(samples[0]["published_pose_matrices"])
    require(node_count>0,"empty published pose")
    for i,sample in enumerate(samples):
        matrices=sample["published_pose_matrices"]
        require(sample["index"]==i and abs(sample["phase"]-sample["logical_frame"]/167)<1e-7 and
                len(matrices)==node_count and all(len(m)==16 and finite(m) for m in matrices) and
                len(sample["live_blend_weights"])==4 and finite(sample["live_blend_weights"]) and
                type(sample["pose_revision"]) is int and sample["pose_revision"]>=0 and
                type(sample["grounded"]) is bool and sample["live_motion_state"] in (0,1,2,3) and
                sample["position_kernel"] in ("SkinCharacterBindPoint","SkinPosition") and
                all(len(v)==3 and finite(v) for v in sample["positions"]),"invalid final presented sample")
        if i:require(sample["pose_revision"]>=samples[i-1]["pose_revision"],"decreasing renderer publication revision")
    # Exact adjacent published matrix repeats prove actual held geometry, not
    # merely a live animation sample at every frame. Require idle/move and mix.
    adjacent_held=[]
    changed=[]
    for prev,now in zip(samples,samples[1:]):
        same=prev["published_pose_matrices"]==now["published_pose_matrices"]
        if same and now["logical_frame"]==prev["logical_frame"]+1:
            require(prev["positions"]==now["positions"],"held matrices produced different body positions")
            adjacent_held.append([prev["logical_frame"],now["logical_frame"]])
        if not same:changed.append(now["logical_frame"])
    states={s["live_motion_state"] for s in samples}
    blended=[s["logical_frame"] for s in samples if sum(w>1e-5 for w in s["live_blend_weights"])>=2]
    require({0,1}<=states and adjacent_held and changed and blended and any(s["grounded"] for s in samples),
            "missing actual idle/move/held/transition/grounded coverage")
    rows,detail,_=audit(d,include_all_body=True)
    for row,sample in zip(rows,samples):
        row.update({k:sample[k] for k in ("logical_frame","pose_revision","live_motion_state","live_blend_weights","grounded","position_kernel")})
    assessed=classify(rows,detail,detail,d["regions"])
    whole=whole_body_summary(rows,d)
    result={"schema":"fate.native.original-presented-body-receipt.v1","source":d["pose_source"],"scope":d["scope"],
            "actual_signed_character_sha256":d["character_sha256"],"signed_project_sha256":d["project_sha256"],
            "signed_move_sha256":d["signed_move_sha256"],"material_sha256":d["material_sha256"],
            "actual_snapshot_sha256":digest(a.dump),"submitted_frames":d["submitted_frames"],
            "sampled_logical_frames":list(PRESENTED_FRAMES),"held_adjacent_frame_pairs":adjacent_held,
            "changed_pose_samples":changed,"live_blended_frames":blended,"observed_live_motion_states":sorted(states),
            "body_vertices":len(d["rest_positions"]),"body_triangles":len(d["triangles"]),
            "arm_influenced_triangles":sum(d["arm_flags"]),"rest_degenerate_triangles":len(d["rest_degenerate"]),
            "adjacency_weld_tolerance_m":WELD_EPS,"proper_crossing_tolerance_m":CROSS_EPS,
            "absolute_arm_geometry":assessed,"whole_body_diagnostic":whole,"artist_approved":False}
    a.output.write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps({"held_adjacent_frame_pairs":adjacent_held,"live_blended_frames":blended,
                      "whole_body_diagnostic":whole},indent=2))
    require(assessed["absolute_no_confirmed_arm_geometry_defect"] and whole["absolute_defect_free"],
            "confirmed defect in actual final native presented body geometry")


if __name__=="__main__":
    arguments=sys.argv[sys.argv.index("--")+1:]
    if arguments and arguments[0]=="--presented":
        parser=argparse.ArgumentParser(description="Strict actual final native presented body geometry gate")
        parser.add_argument("dump",type=Path)
        parser.add_argument("output",type=Path)
        run_presented(parser.parse_args(arguments[1:]))
        sys.exit(0)
    if arguments and arguments[0]=="--single":
        parser=argparse.ArgumentParser(description="Absolute native arm geometry gate on a new separately signed topology")
        parser.add_argument("dump",type=Path)
        parser.add_argument("output",type=Path)
        parser.add_argument("--require-arm-valid",action="store_true")
        parser.add_argument("--require-all-body-valid",action="store_true",help="single-topology strict full-body normal/area/crossing diagnostic")
        run_single(parser.parse_args(arguments[1:]))
        sys.exit(0)
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("baseline",type=Path)
    parser.add_argument("v1",type=Path)
    parser.add_argument("v2",type=Path)
    parser.add_argument("output",type=Path)
    parser.add_argument("--require-no-new-defects",action="store_true",
                        help="fail acceptance if either candidate has new confirmed penetration, inversion or degenerate arm geometry")
    parser.add_argument("--require-absolute-valid",action="store_true",help="fail if any variant has an absolute confirmed arm geometry defect")
    parser.add_argument("--review-all-body",action="store_true",help="classify same-topology full body crossings and nonarm orientation separately; default remains arm scope")
    parser.add_argument("--require-all-body-valid",action="store_true",help="strict all-body same-topology acceptance when --review-all-body is explicit")
    args=parser.parse_args(arguments)
    run(args)
