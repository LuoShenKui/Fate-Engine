"""Stage private diagnostic-only old-Move reviewed X/Y test. No source writes.
The two authored curves are copied from the exact unsigned new-run review,
but deliberately bind the original existing Move SHA, NOT the new gait.
"""
import argparse
import copy
import hashlib
import json
import math
from pathlib import Path
import shutil

OLD_PROJECT="2dc102f405cdc6ba480d167972505c70108daf4fc3443933f5df44c9b1b4d5aa"
OLD_MOVE="82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64"
REVIEW="f1578bac59b5889c4ebf52552b29494a176ebe0fd43b39f67be0747a6803be6f"
V03="dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9"

def need(ok,why):
    if not ok: raise ValueError(why)

def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()

def tree(root):
    out={}
    for p in sorted(root.rglob("*")):
        need(not p.is_symlink(),"no symlink in private original fixture")
        if p.is_file():out[str(p.relative_to(root))]=digest(p)
        else:need(p.is_dir(),"ordinary private fixture paths only")
    return out

def write(path,j):
    need(not path.exists(),"never overwrite diagnostic")
    path.write_text(json.dumps(j,indent=2,allow_nan=False)+"\n",encoding="utf-8")
    return digest(path)

def stage(source,review_path,output):
    source=source.resolve(strict=True); review_path=review_path.resolve(strict=True)
    root=source.parent
    need(digest(source)==OLD_PROJECT and digest(review_path)==REVIEW,"exact pinned old reviewed Project and unsigned source review")
    need(not output.exists() and not output.resolve().is_relative_to(root) and
         not root.is_relative_to(output.resolve()),"isolated new diagnostic directory only")
    original=tree(root)
    need(len(original)==51,"expected original 49 source files plus two diagnostic descriptors")
    doc=json.loads(source.read_text());review=json.loads(review_path.read_text())
    need(review["status"]=="unsigned_review_only" and review["native_admitted"] is False and
         review["physical_or_visual_accepted"] is False and review["runtime_sha256"]==V03 and
         review["old_move_sha256"]==OLD_MOVE,"unsigned source review scope")
    c=doc["character"];m=c["locomotion"]
    move=m["move"]["path"]
    need(move in original and original[move]==m["move"]["sha256"]==OLD_MOVE and
         c["binding"]=="player" and c["presentation_pose_hz"]==12 and
         "presentation_pose_hz_by_state" not in c and "reviewed_move_visual_root_x_curve" not in m and
         m["walk_cycle_meters"]==1.25 and m["player_speed_mps"]==m["move_speed_mps"]==1.875,
         "only explicit fixed 12Hz old-Move diagnostic")
    for k in ("left","right"):
        chain=m["walk_support"][k]
        need("contact_offset_m" not in chain and chain["contact_pivot"]["move_sha256"]==OLD_MOVE and
             chain["max_correction_m"]==.08 and chain["max_planted_slip_mps"]==.12 and
             chain["max_support_edge_slip_mps"]==.6,"existing paired reviewed sole/unchanged caps")
    x=review["move_visual_root_x_curve_review_only"];y=review["move_visual_root_y_curve"]
    need(len(x)==len(y)==17 and x[0][1]==x[-1][1] and y[0][1]==y[-1][1] and
         all(a[0]==b[0]==i/16 and math.isfinite(a[1]) and abs(a[1])<=.020001 and
             math.isfinite(b[1]) and abs(b[1])<=.058001 for i,(a,b) in enumerate(zip(x,y))),
         "actual authored 17 common periodic source keys")
    need(max(q[1] for q in x)>.0199 and min(q[1] for q in x)<-.0199,"nonzero actual authored lateral")
    proposed=copy.deepcopy(doc);p=proposed["character"]["locomotion"]
    p["move_visual_root_y_curve"]=y
    p["reviewed_move_visual_root_x_curve"]={"version":1,"move_sha256":OLD_MOVE,"keys":x}
    undo=copy.deepcopy(proposed);undo["character"]["locomotion"].pop("reviewed_move_visual_root_x_curve")
    undo["character"]["locomotion"]["move_visual_root_y_curve"]=m["move_visual_root_y_curve"]
    need(undo==doc,"no other source changes")
    wrong=copy.deepcopy(proposed);wrong["character"]["locomotion"]["reviewed_move_visual_root_x_curve"]["move_sha256"]="0"*64
    clock=copy.deepcopy(proposed);clock["character"]["locomotion"]["reviewed_move_visual_root_x_curve"]["keys"][1][0]=.03
    # Copy immutable existing closure without touching the source or staging a
    # replacement Move. Entire output is an isolated diagnostic, not production.
    dst=output/"staged";output.mkdir(parents=True)
    shutil.copytree(root,dst)
    need(tree(dst)==original,"copied source bytes exact")
    good_name="old-move-reviewed-visual-root.diagnostic.project.json"
    stale_name="old-move-reviewed-visual-root.stale-move-negative.project.json"
    clock_name="old-move-reviewed-visual-root.wrong-clock-negative.project.json"
    hashes={good_name:write(dst/good_name,proposed),stale_name:write(dst/stale_name,wrong),
            clock_name:write(dst/clock_name,clock)}
    need(tree(root)==original and tree(dst)=={**original,**hashes},"all prior fixture files and source bytes unchanged")
    receipt={"schema":"fate.old-signed-move-reviewed-visual-root-diagnostic.v1",
             "scope":"old original signed Move + explicit diagnostic-only authored X/Y curves; not new fullrun admission",
             "existing_reviewed_project_sha256":OLD_PROJECT,"old_move_sha256":OLD_MOVE,"unsigned_source_review_sha256":REVIEW,
             "body_runtime_sha256":V03,"unchanged_prior_files":len(original),"new_descriptor_sha256":hashes,
             "only_change":"existing paired reviewed sole kept exact; Y curve replaced by authored 17 keys and X v1 profile explicitly bound to old Move",
             "actual_runtime_run":False,"motion_admitted":False,"artist_approved":False}
    write(output/"staging-receipt.json",receipt)
    print(json.dumps(receipt,indent=2))

if __name__=="__main__":
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--source-reviewed-project",type=Path,required=True)
    ap.add_argument("--unsigned-source-review",type=Path,required=True)
    ap.add_argument("--output",type=Path,required=True)
    a=ap.parse_args();stage(a.source_reviewed_project,a.unsigned_source_review,a.output)
