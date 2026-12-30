"""Read-only technical-binding preview. Deliberately cannot emit a usable
Project or new Motion file, cannot sign, cannot stage/default/approve gait.
"""
import argparse
import copy
import hashlib
import json
import math
from pathlib import Path

OLD_XY="e6a3dbd555013d52f096cd461f4d767ae31606bd5aa9aa3a70f044a3353cf183"
OLD_MOVE="82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64"
V03="dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9"
REVIEW="f1578bac59b5889c4ebf52552b29494a176ebe0fd43b39f67be0747a6803be6f"
OZZ="b1325305125a962d892d8938f7d4cab22ba8b22cfbbc6156b91e4d02793b14a7"
REFERENCE="1c5a9a0af2c089acc1e66fa007528de3a9731a283afe81fe2724aef5c58ac2ca"
BASELINE="72332870ca19c1d33c51af5b7d550c7f59c55a89d5b1296b6d81337061327a58"
OLD_TRACE="c6c0b06a6ef21d12d6e8972d79098c7623b3d106794ad7765fbffd48e7a16254"
DRAFT_NAME="fate-original-fullrun-v03-review-only.motion.json"

def need(ok,why):
    if not ok: raise ValueError(why)

def sha(b):return hashlib.sha256(b).hexdigest()
def canonical(j):return json.dumps(j,sort_keys=True,separators=(",",":"),allow_nan=False).encode()
def read(path,expected=None):
    b=Path(path).read_bytes()
    if expected:need(sha(b)==expected,"pinned actual proof digest differs")
    return b
def document(path,expected=None):return json.loads(read(path,expected))
def tree(root):
    out={}
    for p in sorted(root.rglob("*")):
        need(not p.is_symlink(),"private closure must use ordinary paths")
        if p.is_file():out[str(p.relative_to(root))]=sha(read(p))
        else:need(p.is_dir(),"ordinary source paths only")
    return out

def diff(a,b,p=""):
    if isinstance(a,dict) and isinstance(b,dict):
        need(a.keys()==b.keys(),"unexpected descriptor key-set changes")
        return [v for k in a for v in diff(a[k],b[k],p+"/"+k)]
    if a!=b:return [{"json_pointer":p,"old":a,"new":b}]
    return []

def local_point(chain,phase):
    begin,end,_=chain["phase"]
    if not begin<=phase<=end:return None
    q=(phase-begin)/(end-begin)
    # Same piecewise contract as native reviewed sole interpolation.
    pivot=chain["contact_pivot"];keys=pivot["stance_keys"]
    alpha=next((a[1]+(b[1]-a[1])*(q-a[0])/(b[0]-a[0])
                for a,b in zip(keys,keys[1:]) if a[0]<=q<=b[0]),2.)
    i=min(int(alpha),1);f=alpha-i
    m=[pivot["heel_flat_toe_local_m"][k] for k in ("heel","flat","toe")]
    return [(1-f)*m[i][k]+f*m[i+1][k] for k in range(3)]

def transform(m,p,travel):
    return [m[k]*p[0]+m[k+4]*p[1]+m[k+8]*p[2]+m[k+12]+(travel if k==2 else 0) for k in range(3)]

def raw_source_check(reference,contacts,doc):
    ground=contacts["ground_plane_m"]
    support=doc["character"]["locomotion"]["walk_support"]
    result={}
    # Offline source matrices only. This does NOT claim the real 60Hz,
    # held 12Hz presented native solver, Jolt or cloth accepted.
    for side,suffix in (("left","L"),("right","R")):
        heights=[];slips=[];previous=None
        for row in reference["samples"]:
            phase=row["phase"]%1
            p=local_point(support[side],phase)
            if p is None:previous=None;continue
            m=row["visual_model_matrices"]["Fate_Foot."+suffix]
            travel=1.25*row["phase"]
            world=transform(m,p,travel)
            heights.append(world[1]-ground)
            if previous is not None:
                old_here=transform(m,previous[0],travel)
                delta=math.hypot(old_here[0]-previous[1][0],old_here[2]-previous[1][2])
                slips.append(delta)
            previous=(p,world)
        need(len(heights)>=13 and len(slips)==12,"actual source stance sample count")
        result[side]={"raw_source_sample_count":len(heights),"adjacent_same_point_pairs":len(slips),
                      "raw_source_min_vertical_error_m":min(heights),"raw_source_max_vertical_error_m":max(heights),
                      "raw_source_max_horizontal_same_point_delta_m":max(slips)}
        need(max(abs(v) for v in heights)<=.003 and max(slips)<=.003,
             "raw source contact already fails original core/vertical limits")
    return result

def physical_mount_preflight(trace,doc,contacts):
    roots=[];sole=[]
    for line in trace.decode().splitlines():
        if line.startswith("ReviewedVisualRootPose,"):roots.append(json.loads(line.split(",",1)[1]))
        elif line.startswith("ReviewedSolePivot,"):
            row=json.loads(line.split(",",1)[1])
            if row.get("ground_y") is not None:sole.append(row)
    need(len(roots)==168 and len(sole)==74,"actual prior old-X/Y runtime trace closure")
    mount=doc["character"]["position_meters"]
    need(mount==[0,-.02,0] and contacts["ground_plane_m"]==.02,"exact source ground and signed mount")
    max_mount=max(abs(row["actor_model"][12+i]-row["actor_feet"][i]-mount[i]) for row in roots for i in range(3))
    max_ground=max(abs(row["ground_y"]-row["actor_feet"][1]) for row in sole)
    # In actual prior physical movement, the native +Z model axis must face
    # the physical horizontal movement; no world/local sign swap or baked travel.
    dots=[]
    for a,b in zip(roots,roots[1:]):
        d=[b["actor_feet"][i]-a["actor_feet"][i] for i in (0,2)]
        speed=math.hypot(*d);m=b["actor_model"]
        if speed>1e-4 and not b["discontinuity"]:dots.append((d[0]*m[8]+d[1]*m[10])/speed)
    need(len(dots)==132 and min(dots)>.99999 and max_mount<2e-6 and max_ground<2e-6,
         "actual old physical actor ground/mount/forward frame mismatch")
    return {"actual_old_XY_active_floor_rows":len(sole),"actual_moving_forward_rows":len(dots),
            "max_old_actual_floor_minus_actor_feet_abs_m":max_ground,
            "max_old_actual_model_offset_error_m":max_mount,"min_move_direction_dot_model_plus_Z":min(dots),
            "new_actual_source_ground_plane_m":contacts["ground_plane_m"],"unchanged_signed_mount_m":mount}

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    for name in ("old-xy-project","review","ozz-receipt","private-reference","contact-receipt","baseline-receipt","old-xy-trace","output"):
        ap.add_argument("--"+name,type=Path,required=True)
    a=ap.parse_args()
    root=a.old_xy_project.resolve(strict=True).parent
    need(not a.output.exists() and not a.output.resolve().is_relative_to(root),"write only external new preview receipt")
    before_tree=tree(root)
    doc=document(a.old_xy_project,OLD_XY);review=document(a.review,REVIEW);ozz=document(a.ozz_receipt,OZZ)
    ref=document(a.private_reference,REFERENCE);baseline=document(a.baseline_receipt,BASELINE)
    contacts=document(a.contact_receipt,review["offline_contact_sha256"])
    raw=read(a.old_xy_trace,OLD_TRACE)
    need(len(before_tree)==54 and before_tree["cooked.project.json"]==review["old_project_sha256"] and
         before_tree[doc["character"]["locomotion"]["move"]["path"]]==OLD_MOVE and
         DRAFT_NAME not in before_tree,"exact existing closure; no new Move already staged")
    need(review["status"]=="unsigned_review_only" and review["native_admitted"] is False and review["physical_or_visual_accepted"] is False
         and review["runtime_sha256"]==V03 and review["old_move_sha256"]==OLD_MOVE and
         ozz["pass"] is True and ozz["review_sha256"]==REVIEW and ozz["private_blender_reference_sha256"]==REFERENCE and
         ozz["runtime_sha256"]==V03 and ozz["old_move_sha256"]==OLD_MOVE and
         ozz["old_project_sha256"]==review["old_project_sha256"] and ozz["legacy_guard_rejected_unsigned_new_baseline"] is True and
         ozz["malformed_native_decoder_negatives_rejected"]==5,
         "actual unsigned Ozz conversion proof differs")
    for name in ("direct_rotation_samples","settled_visual_root_samples"):
        m=ozz[name];need(m["matrices"]==1254 and m["rigid_sole_markers"]==198 and
            m["max_joint_origin_error_m"]<=.001 and m["max_sole_marker_error_m"]<=.001,"actual Ozz conversion limits")
    need(ref["review_sha256"]==REVIEW and ref["actual_source_head_receipt_pairs_verified"]==330 and
         ref["runtime_sha256"]==V03 and ref["rig"]["native_model_axes"]["z"]=="DCC -Y external travel" and
         baseline["signed_bind_identity_exact"] is True and baseline["strict_absolute_presented_basis_pass"] is False and
         baseline["independent_baseline_relative_basis_pass"] is True and baseline["xy_project_sha256"]==OLD_XY and
         baseline["actual_trace_sha256"]==OLD_TRACE,"actual coordinate and baseline provenance")
    c=doc["character"];m=c["locomotion"]
    need(c["binding"]=="player" and c["presentation_pose_hz"]==12 and m["walk_cycle_meters"]==1.25 and
         m["move_speed_mps"]==m["player_speed_mps"]==1.875 and m["move"]["sha256"]==OLD_MOVE and
         m["move_visual_root_y_curve"]==review["move_visual_root_y_curve"] and
         m["reviewed_move_visual_root_x_curve"]["keys"]==review["move_visual_root_x_curve_review_only"] and
         m["reviewed_move_visual_root_x_curve"]["move_sha256"]==OLD_MOVE,
         "actual source X/Y, old motion travel, mount and presentation preserved")
    for k,window in zip(("left","right"),review["support_windows_review_only"]):
        chain=m["walk_support"][k];need(chain["phase"]==window and chain["contact_pivot"]["move_sha256"]==OLD_MOVE and
            chain["contact_pivot"]["sole_material"]=="Fate_BaseBody_Neutral" and
            all(chain[name]==value for name,value in review["unchanged_caps"].items()),"exact original reviewed rolling windows and caps")
    raw_preflight=raw_source_check(ref,contacts,doc)
    mount=physical_mount_preflight(raw,doc,contacts)
    motion=canonical(review["native_rotation_draft"])
    motion_sha=sha(motion)
    need(motion_sha==review["rotation_draft_canonical_sha256"]==ref["rotation_draft_canonical_sha256"],
         "exact unsigned native reviewed draft bytes")
    proposed=copy.deepcopy(doc);q=proposed["character"]["locomotion"]
    q["move"]={"path":DRAFT_NAME,"sha256":motion_sha}
    for k in ("left","right"):q["walk_support"][k]["contact_pivot"]["move_sha256"]=motion_sha
    q["reviewed_move_visual_root_x_curve"]["move_sha256"]=motion_sha
    changed=diff(doc,proposed)
    expected={
        "/character/locomotion/move/path","/character/locomotion/move/sha256",
        "/character/locomotion/walk_support/left/contact_pivot/move_sha256",
        "/character/locomotion/walk_support/right/contact_pivot/move_sha256",
        "/character/locomotion/reviewed_move_visual_root_x_curve/move_sha256"}
    need({x["json_pointer"] for x in changed}==expected,"exact five proposed binding changes")
    # Never serialize the proposed Project or draft Motion to a usable file.
    potential=sha((json.dumps(proposed,indent=2,allow_nan=False)+"\n").encode())
    need(tree(root)==before_tree,"read-only preview/source closure unchanged")
    preview={"schema":"fate.fullrun-technical-binding-preview.v1","scope":"read-only proposed technical diagnostic only; no usable Project or Motion written",
             "review_sha256":REVIEW,"actual_ozz_receipt_sha256":OZZ,"private_source_reference_sha256":REFERENCE,
             "old_XY_project_sha256":OLD_XY,"actual_old_XY_trace_sha256":OLD_TRACE,"independent_no_X_baseline_sha256":BASELINE,
             "source_closure_count":len(before_tree),"source_closure_inventory_sha256":sha(canonical(before_tree)),
             "potential_technical_motion_sha256":motion_sha,"potential_technical_motion_filename":DRAFT_NAME,
             "potential_technical_project_sha256":potential,"exact_proposed_changed_fields":changed,
             "raw_offline_source_preflight_not_runtime":raw_preflight,"actual_prior_physical_mount_yaw_preflight":mount,
             "unchanged": ["old source Project/Move, all source files", "native rig/skin/material, scene, Recipe, environment, spawn and physics",
                          "12Hz presentation, old Idle/Air, old transition/speed/stride, existing X/Y curves",
                          "both reviewed sole geometry, phases, correction and slip caps, actual actor mount"],
             "required_new_fixture_tests_before_any_admission": ["native loader explicit exact dependency check, wrong digest and old guard rejection",
                 "actual native 168 logical/336 cloth steps, 12Hz held presentation",
                 "strict separate rolling sole core 3mm/edge 12mm/vertical 3mm; strict root observed baseline-relative 2e-6 and absolute bind/source provenance",
                 "actual presented whole-body geometry, Jolt body/garment/hand contact and strict reversal",
                 "360 mono/stereo actual native renders and same-state independently measured evidence; no visual acceptance claimed"],
             "technical_binding_authorized":False,"technical_project_written":False,"motion_admitted":False,"artist_approved":False}
    a.output.write_text(json.dumps(preview,indent=2,allow_nan=False)+"\n",encoding="utf-8")
    print(json.dumps(preview,indent=2))

if __name__=="__main__":main()
