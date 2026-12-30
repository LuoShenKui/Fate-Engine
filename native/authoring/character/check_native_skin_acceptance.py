#!/usr/bin/env python3
"""Check actual native skin audit receipt: arm-only absolute/no-new acceptance.

Known-rejection mode is intentionally limited to the exact diagnostic Move
revisions that this regression exposed. It succeeds only if baseline passes
and both specific bad candidate motions fail, not if arbitrary new art fails.
"""
import argparse
import json
from pathlib import Path

HARD=("confirmed_arm_penetration_pairs","inverse_arm_triangles","low_area_arm_triangles",
      "degenerate_arm_triangles","invalid_transport_arm_triangles")
DELTA=("new_confirmed_arm_penetration_pairs","new_inverse_arm_triangles","new_low_area_arm_triangles",
       "new_degenerate_arm_triangles","new_invalid_transport_arm_triangles")
KNOWN={"baseline":"82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64",
       "v1":"7cb582b53e320ee75229b0891a51a99c2c8b8698c5228f878d226841e16dfc48",
       "v2":"4b726fb6971bd463585fc131b5003bf6c5eae3abca92ddb4cb913e501fca175a"}


def require(value, message):
    if not value:
        raise RuntimeError(message)


def assess(receipt, variant):
    v=receipt["variants"][variant]
    samples=v["samples"]
    differences=v["same_phase_differences"]
    require(len(samples)==len(differences)==33,"incomplete actual native skin sampling")
    for i,(sample,diff) in enumerate(zip(samples,differences)):
        require(sample["index"]==i and abs(sample["phase"]-i/32)<1e-7 and sample["phase"]==diff["phase"],
                "actual sample sequence mismatch")
        require(all(type(sample[k]) is int and sample[k]>=0 for k in HARD) and
                all(type(diff[k]) is int and diff[k]>=0 for k in DELTA),"invalid skin receipt count")
    absolute=all(all(s[k]==0 for k in HARD) for s in samples)
    no_new=all(all(s[k]==0 for k in DELTA) for s in differences)
    require(v["absolute_no_confirmed_arm_geometry_defect"]==absolute and
            v["no_new_confirmed_arm_geometry_defect"]==no_new,"reported skin verdict inconsistent with samples")
    status=absolute and no_new
    print(f"{variant}: {'PASS' if status else 'REJECT'} confirmed arm geometry scope; "
          f"penetrations={max(s[HARD[0]] for s in samples)}, "
          f"inversions={max(s[HARD[1]] for s in samples)}, "
          f"low_area={max(s[HARD[2]] for s in samples)}")
    return status


def assess_all_body(receipt,variant):
    v=receipt["variants"][variant]
    hard=("confirmed_all_body_penetration_pairs","inverse_all_body_triangles","low_area_all_body_triangles",
          "degenerate_all_body_triangles","invalid_transport_all_body_triangles")
    samples=v["samples"]
    require(len(samples)==33 and all(all(type(s[k]) is int and s[k]>=0 for k in hard) for s in samples),
            "explicit whole-body diagnostic is missing or invalid")
    absolute=all(all(s[k]==0 for k in hard) for s in samples) and receipt["rest_degenerate_triangles"]==0
    require(v["whole_body_diagnostic"]["absolute_defect_free"]==absolute,"reported full-body verdict inconsistent with samples")
    print(f"{variant}: {'PASS' if absolute else 'REJECT'} confirmed full body geometry scope; "
          f"penetrations={max(s[hard[0]] for s in samples)}, inversions={max(s[hard[1]] for s in samples)}")
    return absolute


if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("receipt",type=Path)
    p.add_argument("--variant",choices=("baseline","v1","v2","all"),default="all")
    p.add_argument("--known-rejected-v1-v2",action="store_true")
    p.add_argument("--require-all-body-valid",action="store_true",help="also require explicitly captured strict full-body orientation/crossing diagnostic")
    a=p.parse_args()
    d=json.loads(a.receipt.read_text())
    require(d["artist_approved"] is False,"unexpected artistic acceptance")
    if a.known_rejected_v1_v2:
        require(a.variant=="all" and not a.require_all_body_valid,"known rejection mode checks only original arm scope")
        require(d["actual_signed_character_sha256"]==
                "f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d88312bd5d15d785422f1" and
                {k:v["motion_sha256"] for k,v in d["signed_variant_inputs"].items()}==KNOWN,
                "not exact known rejected original body and Move revisions")
        require([assess(d,name) for name in KNOWN]==[True,False,False],
                "known skin defect regression did not produce expected verdicts")
        print("Known-rejection regression passed; V1/V2 geometry acceptance remains REJECTED.")
    else:
        names=KNOWN if a.variant=="all" else (a.variant,)
        require(all([assess(d,name) for name in names]),"confirmed native arm geometry defect")
        if a.require_all_body_valid:
            require(all([assess_all_body(d,name) for name in names]),"confirmed native full-body geometry defect")
