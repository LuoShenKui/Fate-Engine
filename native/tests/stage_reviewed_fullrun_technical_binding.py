"""Private one-time reviewed technical fixture only.
Requires explicit approval of the exact prior preview. No production/ordinary
Move admission, no master/default, no export or signature operation.
"""
import argparse
import copy
import json
from pathlib import Path
import shutil
from preview_reviewed_fullrun_technical_binding import (need,sha,canonical,read,document,tree,diff,
                                                     OLD_XY,OLD_MOVE,REVIEW,OZZ,REFERENCE,DRAFT_NAME)

APPROVED_PREVIEW="cd0cea539d8d78ef7ce742d21dd7e9c80994ff7bcbc202d5db919ad43a04f7fc"
MOTION="dde578faadef802b79caa4b3878d2efa54e604fcd33ed7dc304195daf89ff6e9"
PROJECT="d8b35576453b8bf083f17dec372026dcd234ed4088667c1e542027ba49f874e7"
POSITIVE="fullrun-v03-technical-diagnostic.project.json"

def encoded(j):
    return (json.dumps(j,indent=2,allow_nan=False)+"\n").encode()

def stage(a):
    source=a.old_xy_project.resolve(strict=True);root=source.parent
    need(a.approved_preview_sha256==APPROVED_PREVIEW,"explicit approval of exact preview required")
    preview=document(a.approved_preview,APPROVED_PREVIEW)
    review=document(a.review,REVIEW)
    ozz=document(a.ozz_receipt,OZZ)
    original=document(source,OLD_XY)
    before=tree(root)
    need(len(before)==54 and sha(canonical(before))==preview["source_closure_inventory_sha256"] and
         before[original["character"]["locomotion"]["move"]["path"]]==OLD_MOVE,
         "exact immutable reviewed original source closure")
    need(preview["schema"]=="fate.fullrun-technical-binding-preview.v1" and
         preview["technical_project_written"] is False and preview["motion_admitted"] is False and preview["artist_approved"] is False and
         preview["potential_technical_motion_sha256"]==MOTION and preview["potential_technical_project_sha256"]==PROJECT and
         review["native_admitted"] is False and ozz["pass"] is True and ozz["review_sha256"]==REVIEW and
         ozz["private_blender_reference_sha256"]==REFERENCE and ozz["legacy_guard_rejected_unsigned_new_baseline"] is True,
         "exact approved technical preview, independent Ozz receipt, no art admission")
    motion=canonical(review["native_rotation_draft"])
    need(sha(motion)==MOTION==review["rotation_draft_canonical_sha256"],"exact canonical unsigned source draft")
    proposed=copy.deepcopy(original)
    modes=proposed["character"]["locomotion"]
    modes["move"]={"path":DRAFT_NAME,"sha256":MOTION}
    for side in ("left","right"):modes["walk_support"][side]["contact_pivot"]["move_sha256"]=MOTION
    modes["reviewed_move_visual_root_x_curve"]["move_sha256"]=MOTION
    need(diff(original,proposed)==preview["exact_proposed_changed_fields"] and sha(encoded(proposed))==PROJECT,
         "only approved five JSON values changed; exact potential descriptor")
    stale=copy.deepcopy(proposed)
    stale["character"]["locomotion"]["walk_support"]["left"]["contact_pivot"]["move_sha256"]=OLD_MOVE
    wrong=copy.deepcopy(proposed)
    wrong["character"]["locomotion"]["move"]["sha256"]=OLD_MOVE
    # Do not add these to default project, production Cook, package/export,
    # source directories or original fixture. Only fresh private closure.
    dst=a.output/"staged"
    need(not a.output.exists() and not a.output.resolve().is_relative_to(root) and
         not root.is_relative_to(a.output.resolve()),"fresh private isolated technical fixture only")
    need(all(n not in before for n in (DRAFT_NAME,POSITIVE,"fullrun-v03-technical.stale-pivot-negative.project.json",
                                       "fullrun-v03-technical.stale-motion-negative.project.json")),"no existing candidate")
    a.output.mkdir(parents=True)
    shutil.copytree(root,dst)
    need(tree(dst)==before,"prior 54 files byte exact")
    new={DRAFT_NAME:motion,POSITIVE:encoded(proposed),
         "fullrun-v03-technical.stale-pivot-negative.project.json":encoded(stale),
         "fullrun-v03-technical.stale-motion-negative.project.json":encoded(wrong)}
    for name,data in new.items():
        p=dst/name
        need(not p.exists(),"never overwrite any source")
        p.write_bytes(data)
    added={n:sha(v) for n,v in new.items()}
    need(tree(root)==before and tree(dst)=={**before,**added},"actual old source bytes exact; complete isolated new closure")
    receipt={"schema":"fate.fullrun-private-technical-binding-receipt.v1",
             "scope":"exact root-approved private technical fixture only; no production, ordinary reviewed Move admission, distribution, export or signing",
             "approved_preview_sha256":APPROVED_PREVIEW,"prior_project_sha256":OLD_XY,
             "unsigned_review_sha256":REVIEW,"independent_ozz_receipt_sha256":OZZ,
             "unchanged_prior_files":len(before),"unchanged_prior_inventory_sha256":sha(canonical(before)),
             "new_files_sha256":added,"exact_changed_fields":preview["exact_proposed_changed_fields"],
             "technical_binding_authorized":True,"technical_fixture_written":True,"actual_runtime_run":False,
             "motion_admitted":False,"artist_approved":False,"production_or_distribution_approved":False}
    (a.output/"staging-receipt.json").write_bytes(encoded(receipt))
    print(json.dumps(receipt,indent=2))

if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__)
    for n in ("old-xy-project","approved-preview","review","ozz-receipt","output"):
        ap.add_argument("--"+n,type=Path,required=True)
    ap.add_argument("--approved-preview-sha256",required=True)
    stage(ap.parse_args())
