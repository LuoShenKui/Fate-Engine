"""Pure explicit local generic v2 pose-review selection, no runtime authority."""
import math
from verify_generic_multisurface_glb import need,shape,arr,ident,number,digest_string,strict
from generic_multisurface_handoff_v2 import canonical,pin
SCHEMA="fate.artist.generic-multisurface-pose-selection.v2"
EPS=2e-6
MOVEMENT_MIN=.02
def validate(spec,plan):
    shape(spec,("schema","source_sha256","plan_sha256","stage_receipt_sha256","cold_receipt_sha256","rotations","required_moving_owners","require_mixed_positive"))
    need(spec["schema"]==SCHEMA and all(digest_string(spec[k]) for k in ("source_sha256","plan_sha256","stage_receipt_sha256","cold_receipt_sha256")),"exact explicit pose selection lineage")
    bones={b["id"] for b in plan["bones"]};owners={s["id"] for s in plan["surfaces"]};used=set()
    for row in arr(spec["rotations"],1,min(8,len(bones))):
        shape(row,("bone_id","local_axis","degrees"));k=row["bone_id"];axis=row["local_axis"];degrees=row["degrees"]
        need(ident(k) and k in bones and k not in used and type(axis)is list and len(axis)==3 and all(number(x) for x in axis) and abs(sum(x*x for x in axis)-1)<=EPS
             and number(degrees) and 0<abs(degrees)<=90,"explicit unique stable bone local unit axis and bounded nonzero rotation")
        used.add(k)
    rr=arr(spec["required_moving_owners"],1,len(owners))
    need(all(ident(k) and k in owners for k in rr) and len(set(rr))==len(rr) and type(spec["require_mixed_positive"])is bool,"explicit actual positive owner requirements")
    return spec
def read_spec(path,h,plan):
    raw=pin(path,h,1024*1024);sp=validate(strict(raw,1024*1024),plan);need(canonical(sp)==raw,"exact canonical explicit pose selection");return sp,raw

def affected_nodes(nodes,rotations):
    """Actual graph descendants of explicit local rotations, no inferred anatomy."""
    parents={n["id"]:n["parent"] for n in nodes};selected={r["bone_id"] for r in rotations};out=set()
    need(selected and selected<=set(parents),"actual selected stable nodes")
    for k in parents:
        n=k;seen=set()
        while n is not None:
            need(n in parents and n not in seen,"actual pose graph ancestry");seen.add(n)
            if n in selected:out.add(k)
            n=parents[n]
    return out
