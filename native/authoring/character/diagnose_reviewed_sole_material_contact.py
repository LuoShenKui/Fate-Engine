"""Read-only actual material-contact causal diagnosis; not an acceptance gate.

Compares exact old signed Move with and without incompatible source X/Y overlay,
then reports a separate actual Blender source oracle + actual unsigned native
Ozz conversion bound for the new fullrun. Optional real candidate trace is
measured separately; never invent a missing runtime result or alter gates.
"""
import argparse
import hashlib
import json
import math
from pathlib import Path

OLD="2dc102f405cdc6ba480d167972505c70108daf4fc3443933f5df44c9b1b4d5aa"
OVERLAY="e6a3dbd555013d52f096cd461f4d767ae31606bd5aa9aa3a70f044a3353cf183"
CANDIDATE="d8b35576453b8bf083f17dec372026dcd234ed4088667c1e542027ba49f874e7"
OLD_MOVE="82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64"
NEW_MOVE="dde578faadef802b79caa4b3878d2efa54e604fcd33ed7dc304195daf89ff6e9"
V03="dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9"
OLD_LOG="d2f031fb1ff2af31024cd800c8defa243e1b2744807078fdab9f8146b1f16014"
OVERLAY_LOG="c6c0b06a6ef21d12d6e8972d79098c7623b3d106794ad7765fbffd48e7a16254"
REVIEW="f1578bac59b5889c4ebf52552b29494a176ebe0fd43b39f67be0747a6803be6f"
ORACLE="1c5a9a0af2c089acc1e66fa007528de3a9731a283afe81fe2724aef5c58ac2ca"
OZZ="b1325305125a962d892d8938f7d4cab22ba8b22cfbbc6156b91e4d02793b14a7"
SOLE_MAP="9e909f83c78ed9ee162b3a1ecfee6c564fc1d05272cb73582c8a82763d9bc117"
CORE=.003; EDGE=.012; VERTICAL=.003
KEYS=("heel","flat","toe")

def need(ok,why):
    if not ok:raise ValueError(why)

def sha(raw):return hashlib.sha256(raw).hexdigest()
def read(path,expected=None):
    b=Path(path).read_bytes()
    if expected:need(sha(b)==expected,"exact diagnostic input digest differs")
    return b
def document(path,expected=None):return json.loads(read(path,expected))
def vec(p,n=3):
    need(isinstance(p,list) and len(p)==n and all(type(a) in (int,float) and math.isfinite(a) for a in p),"finite actual vector/matrix")
    return p
def add(a,b):return [x+y for x,y in zip(a,b)]
def sub(a,b):return [x-y for x,y in zip(a,b)]
def dist(a,b):return math.sqrt(sum((x-y)**2 for x,y in zip(a,b)))
def mix(a,b,f):return [x+(y-x)*f for x,y in zip(a,b)]
def transform(m,p):return [m[k]*p[0]+m[k+4]*p[1]+m[k+8]*p[2]+m[k+12] for k in range(3)]
def compose(a,b):return [sum(a[4*k+r]*b[4*c+k] for k in range(4)) for c in range(4) for r in range(4)]
def basis(m):return [m[i] for i in (0,1,2,4,5,6,8,9,10)]
def curve(keys,p):
    for a,b in zip(keys,keys[1:]):
        if p<=b[0]:return a[1]+(b[1]-a[1])*max(0.,min(1.,(p-a[0])/(b[0]-a[0])))
    return keys[-1][1]
def point(chain,phase):
    begin,end,_=chain["phase"];length=(end-begin)%1
    progress=(phase-begin)%1
    need(progress<=length+1e-7,"active displayed phase not signed stance")
    weight=curve(chain["contact_pivot"]["stance_keys"],progress/length)
    i=min(int(weight),1);f=weight-i
    local=[chain["contact_pivot"]["heel_flat_toe_local_m"][k] for k in KEYS]
    return mix(local[i],local[i+1],f),i,f

def parsed_trace(path,project,project_sha,expected_log=None):
    raw=read(path,expected_log);contracts={};rows={};summary=None
    chains=project["character"]["locomotion"]["walk_support"]
    move=project["character"]["locomotion"]["move"]["sha256"]
    for line in raw.decode().splitlines():
        for prefix in ("ReviewedSoleContract,","ReviewedSolePivot,","ReviewedSoleTraceSummary,"):
            if not line.startswith(prefix):continue
            row=json.loads(line[len(prefix):])
            if prefix=="ReviewedSoleContract,":
                side=row["side"];need(side in (0,1) and side not in contracts,"unique trace contract")
                chain=chains["right" if side else "left"]
                need(row["project_sha256"]==project_sha and row["character_sha256"]==V03 and row["move_sha256"]==move and
                     row["window"]==chain["phase"] and row["contact_pivot"]==chain["contact_pivot"],"exact trace contract source")
                contracts[side]=row
            elif prefix=="ReviewedSolePivot,":
                k=(row["frame"],row["side"]);need(k not in rows and row["side"] in (0,1),"unique actual frame/side")
                rows[k]=row
            else:need(summary is None,"unique actual summary");summary=row
    need(set(contracts)=={0,1} and set(rows)=={(i,s) for i in range(168) for s in (0,1)} and
         summary=={"frames":168,"submitted_frames":168,"rows":336,"complete":True},"complete actual native sole trace; no inferred missing samples")
    return sha(raw),contracts,rows

def trace_metrics(project,rows):
    chains=project["character"]["locomotion"]["walk_support"]
    records={};max_affine=max_material=max_local=max_material_to_affine=max_vertical_sum=max_pair=max_migration=0.
    by_side={str(s):{"active":0,"vertical_min_m":math.inf,"vertical_max_m":-math.inf,
                    "same_point_horizontal_max_m":0.,"same_pose_migration_horizontal_max_m":0.,
                    "same_pose_migration_vertical_max_m":0.,"vertical_over_3mm_rows":0} for s in (0,1)}
    previous={}
    for k,row in sorted(rows.items()):
        frame,side=k
        if row["contact_local"] is None:
            previous.pop(side,None);continue
        need(row["contact_world"] is not None and row["ground_y"] is not None and row["shown_phase"] is not None,
             "active point requires actual floor and presented phase")
        chain=chains["right" if side else "left"]
        lp,i,f=point(chain,row["shown_phase"])
        local=vec(row["contact_local"]);max_local=max(max_local,dist(lp,local))
        a=vec(row["actor_model"],16);ankle=vec(row["ankle_pose"],16);world=vec(row["world_ankle_matrix"],16)
        independent=compose(a,ankle);max_affine=max(max_affine,max(abs(x-y) for x,y in zip(independent,world)))
        actual=vec(row["contact_world"])
        expected=transform(world,local);max_material=max(max_material,dist(expected,actual))
        # Exact actual renderer CPU skin landmark positions, measured from
        # original signed indexed heel/flat/toe vertices. Linear interpolation
        # selects the material point between those actual physical markers.
        markers=[vec(m) for m in row["published_landmarks_world"]]
        need(len(markers)==3,"actual signed heel/flat/toe rendered marker count")
        material=mix(markers[i],markers[i+1],f)
        max_material_to_affine=max(max_material_to_affine,dist(material,actual))
        g=row["ground_y"];need(math.isfinite(g),"finite measured ground")
        surface=a[13]-g
        ankle_origin=world[13]-a[13]
        material_offset=world[1]*local[0]+world[5]*local[1]+world[9]*local[2]
        error=actual[1]-g
        max_vertical_sum=max(max_vertical_sum,abs(error-(surface+ankle_origin+material_offset)))
        stats=by_side[str(side)];stats["active"]+=1
        stats["vertical_min_m"]=min(stats["vertical_min_m"],error);stats["vertical_max_m"]=max(stats["vertical_max_m"],error)
        stats["vertical_over_3mm_rows"]+=abs(error)>VERTICAL
        if side in previous and previous[side][0]+1==frame:
            frame0,old_local,old_world=previous[side]
            old_here=transform(world,old_local)
            same=sub(old_here,old_world);migration=sub(actual,old_here)
            max_pair=max(max_pair,dist(same,vec(row["same_point_delta"])))
            max_migration=max(max_migration,dist(migration,vec(row["pivot_migration"])))
            stats["same_point_horizontal_max_m"]=max(stats["same_point_horizontal_max_m"],math.hypot(same[0],same[2]))
            stats["same_pose_migration_horizontal_max_m"]=max(stats["same_pose_migration_horizontal_max_m"],math.hypot(migration[0],migration[2]))
            stats["same_pose_migration_vertical_max_m"]=max(stats["same_pose_migration_vertical_max_m"],abs(migration[1]))
        previous[side]=(frame,local,actual)
        records[k]={"vertical":error,"surface_actor_mount":surface,"ankle_origin":ankle_origin,
                    "material_offset":material_offset,"basis":basis(world),"local":local,"phase":row["shown_phase"],
                    "weight":row["shown_weight"],"world":actual,"material_world":material,
                    "ground":g,"actor":vec(row["actor_feet"])}
    need(records and max_local<=2e-6 and max_affine<=2e-6 and max_material<=2e-6 and
         max_material_to_affine<=.00051 and max_vertical_sum<=2e-6 and max_pair<=2e-6 and max_migration<=2e-6,
         "diagnostic trace/material identity arithmetic differs; no causal attribution")
    return records,{"active_rows":len(records),"max_contact_local_reconstruction_error_m":max_local,
                    "max_actual_actor_ankle_composition_element_error":max_affine,
                    "max_actual_contact_world_transform_error_m":max_material,
                    "max_published_actual_material_marker_interpolation_error_m":max_material_to_affine,
                    "max_vertical_decomposition_error_m":max_vertical_sum,
                    "max_independent_same_point_delta_error_m":max_pair,
                    "max_independent_same_pose_migration_error_m":max_migration,"sides":by_side}

def actual_overlay_cause(old,overlay,old_project,overlay_project):
    need(set(old)==set(overlay) and len(old)==74,"exact paired old Move active sample coverage")
    c0=old_project["character"]["locomotion"]["move_visual_root_y_curve"]
    c1=overlay_project["character"]["locomotion"]["move_visual_root_y_curve"]
    residuals=[];root_deltas=[];surface_deltas=[];basis_deltas=[];material_deltas=[];actor_deltas=[]
    for k in sorted(old):
        a,b=old[k],overlay[k]
        need(a["local"]==b["local"] and a["phase"]==b["phase"] and a["weight"]==b["weight"],
             "same exact material and displayed old motion clock on every row")
        y=(curve(c1,b["phase"])-curve(c0,a["phase"]))*a["weight"]
        observed=b["vertical"]-a["vertical"]
        surface=b["surface_actor_mount"]-a["surface_actor_mount"]
        residuals.append((abs(observed-y-surface),k))
        root_deltas.append(abs(y));surface_deltas.append(abs(surface))
        basis_deltas.append(max(abs(x-y) for x,y in zip(a["basis"],b["basis"])))
        material_deltas.append(abs(b["material_offset"]-a["material_offset"]))
        actor_deltas.append(dist(a["actor"],b["actor"]))
    worst=max(residuals)
    return {"paired_actual_same_material_rows":len(old),"max_observed_vertical_delta_m":max(abs(overlay[k]["vertical"]-old[k]["vertical"]) for k in old),
            "max_signed_shown_root_y_delta_m":max(root_deltas),"max_ground_actor_mount_delta_m":max(surface_deltas),
            "max_actual_ankle_basis_difference":max(basis_deltas),"max_actual_local_material_offset_vertical_difference_m":max(material_deltas),
            "max_actual_actor_feet_difference_m":max(actor_deltas),
            "max_unexplained_vertical_after_signed_root_and_measured_surface_m":worst[0],
            "worst_unexplained_frame_side":list(worst[1]),
            "rms_unexplained_vertical_m":math.sqrt(sum(e[0]**2 for e in residuals)/len(residuals)),
            "old_overlay_vertical_failure_causal_root_y_only":worst[0]<=2e-6 and max(basis_deltas)==0 and max(material_deltas)<=2e-6,
            "old_overlay_vertical_gate_not_waived": max(abs(r["vertical"]) for r in overlay.values())>VERTICAL}

def candidate_source(candidate,review,reference,ozz,source_contact,sole_map):
    m=candidate["character"]["locomotion"]
    need(m["move"]["sha256"]==NEW_MOVE and review["rotation_draft_canonical_sha256"]==NEW_MOVE and
         m["reviewed_move_visual_root_x_curve"]["move_sha256"]==NEW_MOVE and
         m["reviewed_move_visual_root_x_curve"]["keys"]==review["move_visual_root_x_curve_review_only"] and
         m["move_visual_root_y_curve"]==review["move_visual_root_y_curve"] and
         ozz["pass"] is True and ozz["review_sha256"]==REVIEW and ozz["private_blender_reference_sha256"]==ORACLE and
         reference["rotation_draft_canonical_sha256"]==NEW_MOVE and reference["actual_source_head_receipt_pairs_verified"]==330,
         "exact actual unsigned native conversion and candidate source curves")
    need(sole_map["cooked_glb_sha256"]==V03 and sole_map["native_admitted"] is False,
         "exact actual independent rigid source marker mapping")
    ground=source_contact["ground_plane_m"]
    result={}
    native_max=ozz["settled_visual_root_samples"]["max_sole_marker_error_m"]
    need(ozz["settled_visual_root_samples"]["rigid_sole_markers"]==198 and native_max<=.001,
         "actual settled native source marker conversion proof")
    for side,suffix in (("left","L"),("right","R")):
        chain=m["walk_support"][side];need(chain["contact_pivot"]["move_sha256"]==NEW_MOVE,"candidate reviewed same Move")
        for key in KEYS:
            entry=sole_map["landmarks"][suffix][key]["cooked"]
            need(entry["rigid_weight"]==1 and entry["material"]=="Fate_BaseBody_Neutral" and
                 dist(entry["native_ankle_local_xyz_m"],chain["contact_pivot"]["heel_flat_toe_local_m"][key])<=1e-7,
                 "actual original rigid source marker matches signed candidate")
        vertical=[];slips=[];previous=None
        for row in reference["samples"]:
            phase=row["phase"]%1;begin,end,_=chain["phase"]
            if not begin<=phase<end:previous=None;continue
            local,_,_=point(chain,phase);bone=row["visual_model_matrices"]["Fate_Foot."+suffix]
            def world(p):
                q=transform(bone,p);q[2]+=1.25*row["phase"];return q
            position=world(local);vertical.append(position[1]-ground)
            if previous:slips.append(math.hypot(*(sub(world(previous[0]),previous[1])[i] for i in (0,2))))
            previous=(local,position)
        # Interpolated point is a convex blend of rigid markers. For raw
        # sampled conversion only, its displacement is bounded by the actual
        # measured worst marker error; not the actual native presented pose.
        result[side]={"offline_source_samples":len(vertical),"offline_adjacent_same_point_pairs":len(slips),
                      "raw_source_min_vertical_error_m":min(vertical),"raw_source_max_vertical_error_m":max(vertical),
                      "raw_source_max_same_point_horizontal_delta_m":max(slips),
                      "actual_native_ozz_settled_rigid_marker_conversion_max_error_m":native_max,
                      "conservative_raw_48Hz_vertical_bound_m_not_runtime":max(map(abs,vertical))+native_max}
    return {"scope":"actual Blender source matrices + actual unsigned native Ozz conversion receipt + independently mapped rigid original markers; not final 60/12Hz held/Jolt/cloth runtime",
            "sides":result}

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    for name in ("old-project","old-log","overlay-project","overlay-log","candidate-project","review","private-reference",
                 "ozz-receipt","source-contact","sole-map","output"):
        ap.add_argument("--"+name,type=Path,required=True)
    ap.add_argument("--candidate-log",type=Path)
    ap.add_argument("--candidate-log-sha256")
    a=ap.parse_args()
    old=document(a.old_project,OLD);overlay=document(a.overlay_project,OVERLAY);candidate=document(a.candidate_project,CANDIDATE)
    # Existing actual source closure comparison, no writes or re-signing.
    for d in (old,overlay):
        need(d["character"]["locomotion"]["move"]["sha256"]==OLD_MOVE,"same actual original old Move")
    adjusted=json.loads(json.dumps(overlay))
    adjusted["character"]["locomotion"].pop("reviewed_move_visual_root_x_curve")
    adjusted["character"]["locomotion"]["move_visual_root_y_curve"]=old["character"]["locomotion"]["move_visual_root_y_curve"]
    need(adjusted==old,"old overlay only exact two visual root channels differ")
    h0,c0,r0=parsed_trace(a.old_log,old,OLD,OLD_LOG);h1,c1,r1=parsed_trace(a.overlay_log,overlay,OVERLAY,OVERLAY_LOG)
    for s in (0,1):
        need(c0[s]["landmark_vertices"]==c1[s]["landmark_vertices"] and c0[s]["ankle_node"]==c1[s]["ankle_node"],
             "same actual physical rigid marker indexes for old pair")
    v0,m0=trace_metrics(old,r0);v1,m1=trace_metrics(overlay,r1)
    cause=actual_overlay_cause(v0,v1,old,overlay)
    review=document(a.review,REVIEW);ref=document(a.private_reference,ORACLE);ozz=document(a.ozz_receipt,OZZ)
    source=document(a.source_contact,review["offline_contact_sha256"]);sole_map=document(a.sole_map,SOLE_MAP)
    preflight=candidate_source(candidate,review,ref,ozz,source,sole_map)
    def check_marker_indexes(contracts):
        for side,suffix in ((0,"L"),(1,"R")):
            actual=contracts[side]["landmark_vertices"]
            need(len(actual)==3,"actual physical marker count")
            for marker,name in zip(actual,KEYS):
                entered=sole_map["landmarks"][suffix][name]["cooked"]
                need(len(marker)==2 and marker[1] in entered["vertex_indices"] and
                     entered["material"]=="Fate_BaseBody_Neutral" and entered["rigid_weight"]==1,
                     "actual rendered index must match independent signed V03 source/native rigid mapping")
    check_marker_indexes(c0);check_marker_indexes(c1)
    result={"schema":"fate.reviewed-material-sole-contact-diagnosis.v1","diagnostic_only":True,"existing_strict_acceptance_unchanged":True,
            "actual_old_log_sha256":h0,"actual_old_overlay_log_sha256":h1,
            "old_actual_measurement":m0,"old_overlay_actual_measurement":m1,"old_overlay_causal_breakdown":cause,
            "candidate_project_sha256":CANDIDATE,"candidate_source_review_sha256":REVIEW,"actual_unsigned_ozz_receipt_sha256":OZZ,
            "actual_source_oracle_sha256":ORACLE,"actual_rigid_marker_map_sha256":SOLE_MAP,"old_and_overlay_exact_rigid_marker_indexes_each":6,"candidate_offline_source":preflight,
            "candidate_actual_trace_evaluated":False,"motion_admitted":False,"artist_approved":False}
    need(bool(a.candidate_log)==bool(a.candidate_log_sha256),"pin exact actual candidate trace independently")
    if a.candidate_log:
        h,c,r=parsed_trace(a.candidate_log,candidate,CANDIDATE,a.candidate_log_sha256)
        check_marker_indexes(c)
        for s in (0,1):need(c[s]["landmark_vertices"]==c0[s]["landmark_vertices"],"actual candidate same original rigid marker geometry")
        _,measured=trace_metrics(candidate,r)
        result.update({"candidate_actual_trace_evaluated":True,"candidate_actual_trace_sha256":h,
                       "candidate_actual_material_surface_diagnosis":measured,"candidate_actual_exact_rigid_marker_indexes":6})
    need(not a.output.exists(),"new diagnostic receipt only")
    a.output.write_text(json.dumps(result,indent=2,allow_nan=False)+"\n",encoding="utf-8")
    print(json.dumps(result,indent=2))
if __name__=="__main__":main()
