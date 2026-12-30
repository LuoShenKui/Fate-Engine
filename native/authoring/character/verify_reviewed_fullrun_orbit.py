#!/usr/bin/env python3
"""Separate reviewed-gait orbit and physical garment evidence.

Retains existing original 168/336 cloth/360/stereo criteria but does not
apply the old fixed-heel/toe predicate to a reviewed rolling sole.
Original legacy verifier is untouched. Rolling sole, visual root and
actual final body mesh gates are independent.
"""
import argparse
import json
import math
from pathlib import Path

import verify_original_runtime_orbit as original
import verify_reviewed_rolling_sole as reviewed
from preflight_original_dcc_glb import GLB

require=reviewed.require


def cloth_metrics(lines):
    cloth=original.numeric_frames(lines,"StreetJoltCloth",10)
    contact=original.numeric_frames(lines,"StreetGarmentContact",6)
    require(all(r[1]==2*(i+1) and r[2] in (0,1) and r[3]>=0 and r[4]>=0 and r[5]>=0 and r[7]>=0 and
                r[8]>=0 and r[8]==int(r[8]) and r[9]>0 for i,r in enumerate(cloth)),
            "wrong actual 336 cloth tick schedule or finite cloth metrics")
    require(all(r[1]>=0 and r[1]==int(r[1]) and r[2]>=0 and r[2]==int(r[2]) and
                r[3]>=0 and r[4]>=0 and r[5]>=0 for r in contact),"invalid actual garment contact metrics")
    metrics={"logical_frames":168,"cloth_steps":336,"pin_error":max(r[3]for r in cloth),
             "cage_strain":max(r[5]for r in cloth),"mapped_strain":max(r[7]for r in cloth),
             "capsule_clearance":min(r[6]for r in cloth),"max_retries":max(r[8]for r in cloth),
             "contact_initial_pairs_max":int(max(r[1]for r in contact)),
             "contact_remaining_pairs_max":int(max(r[2]for r in contact))}
    metrics["existing_cloth_contact_limits_pass"]=(metrics["pin_error"]<=.0005 and metrics["cage_strain"]<.5 and
         metrics["mapped_strain"]<.5 and metrics["capsule_clearance"]>=-.0005 and metrics["max_retries"]==0 and
         metrics["contact_remaining_pairs_max"]==0)
    return metrics


def hand_metrics(lines):
    entries=original.rows(lines,"OriginalHandGarmentContact")
    summary=original.rows(lines,"OriginalHandGarmentAuditSummary")
    if not entries and not summary:
        # Legacy VRM tags deliberately not accepted for the original rig.
        return {"actual_original_hand_probe_present":False,"hand_contact_pass":None}
    require(len(summary)==1 and len(summary[0])==5,"missing actual original hand/garment summary")
    frames,count,peak,complete,clear=map(int,summary[0])
    by={}
    for r in entries:
        require(len(r)==5,"invalid actual original hand contact row")
        frame,side,slot,triangles,pairs=map(int,r)
        require(0<=frame<168 and side in (0,1) and slot>=0 and triangles>0 and pairs>=0,
                "invalid actual original hand contact metric")
        one=by.setdefault(frame,{})
        key=(side,slot)
        require(key not in one,"duplicate actual original hand contact slot")
        one[key]=(triangles,pairs)
    require(set(by)==set(range(168)) and frames==168 and count==len(entries) and complete==1,
            "incomplete actual original hand garment slots/frame coverage")
    keys=set(by[0]);slots={slot for side,slot in keys}
    require(slots==set(range(len(slots))) and keys=={(side,slot)for side in (0,1)for slot in slots} and
            all(set(x)==keys and all(x[k][0]==by[0][k][0]for k in keys)for x in by.values()),
            "incomplete bilateral original hand or garment triangle coverage")
    actual_peak=max(p for x in by.values() for _,p in x.values())
    require(peak==actual_peak and clear==int(actual_peak==0),"actual original hand contact summary inconsistent")
    return {"actual_original_hand_probe_present":True,"actual_frames":frames,"contact_slots_per_side":len(slots),
            "indexed_triangles_per_side_slot":{str(k):v[0]for k,v in by[0].items()},
            "max_intersection_pairs":actual_peak,"hand_contact_pass":bool(clear)}


def expected_original_hand_triangles(project,expected):
    # Independent actual cooked GLB source rows, same named descendant
    # predicate and float32 accumulated .5 weight membership as native.
    # Current specific original fullrun uses one shared body/skirt stream.
    d=reviewed.strict_json(project.read_bytes())["character"]
    manifest=reviewed.local_file(project.parent,d["asset_manifest"])
    runtime=reviewed.strict_json(manifest.read_bytes())["runtime"]
    payload=reviewed.local_file(manifest.parent,runtime["entry"])
    require(reviewed.digest_file(payload)==expected[0]["character_sha256"],"actual hand source GLB changed")
    g=GLB(payload.read_bytes());nodes=g.doc["nodes"]
    profile=reviewed.local_file(project.parent,d["material_profile"]["path"])
    require(reviewed.digest_file(profile)==expected[0]["material_sha256"],"actual hand material profile changed")
    materials=reviewed.strict_json(profile.read_bytes())["materials"]
    slots=[(k,v["garment_contact"]["body_slot"])for k,v in materials.items()if "garment_contact"in v]
    require(slots==[("Fate_Original_Pleated_Skirt","Fate_BaseBody_Neutral")],"unsupported actual original hand body/garment slot inventory")
    def unique(name):
        matches=[i for i,n in enumerate(nodes)if n.get("name")==name]
        require(len(matches)==1,"missing unique original hand source node "+name);return matches[0]
    def primitive(name,slot):
        n=nodes[unique(name)];ps=g.doc["meshes"][n["mesh"]]["primitives"]
        require(len(ps)==1 and g.doc["materials"][ps[0]["material"]]["name"]==slot,"incorrect signed source mesh/material role")
        return n,ps[0]
    body,b=primitive("Fate_BaseBody_v01","Fate_BaseBody_Neutral");skirt,s=primitive("Fate_Original_Pleated_Skirt","Fate_Original_Pleated_Skirt")
    require(body["skin"]==skirt["skin"] and b["attributes"]==s["attributes"],"original hand source body/garment shared stream differs")
    parents={}
    for i,n in enumerate(nodes):
        for c in n.get("children",[]):
            require(c not in parents,"invalid signed original rig parent");parents[c]=i
    def acc(i):
        a=g.doc["accessors"][i]
        return list(g.accessor(i,a["type"],[a["componentType"]])[2])
    joints=acc(b["attributes"]["JOINTS_0"]);weights=acc(b["attributes"]["WEIGHTS_0"])
    palette=g.doc["skins"][body["skin"]]["joints"];indices=[i[0]for i in acc(b["indices"])]
    result={}
    for side,suffix in enumerate(("L","R")):
        root=unique("Fate_ForeArm."+suffix);hand=unique("Fate_Hand."+suffix)
        require(parents.get(hand)==root,"original signed hand hierarchy changed")
        def belongs(node):
            seen=set()
            while node!=root and node in parents:
                require(node not in seen,"cyclic original rig hierarchy");seen.add(node);node=parents[node]
            return node==root
        limb=[]
        for js,ws in zip(joints,weights):
            weight=0.
            for j,w in zip(js,ws):
                if w>0 and belongs(palette[j]):weight=reviewed.f32(weight+w)
            limb.append(weight>=.5)
        count=sum(any(limb[i]for i in indices[k:k+3])for k in range(0,len(indices),3))
        require(count>0,"missing actual signed original limb triangles")
        result[str((side,0))]=count
    return result


def orbit_metrics(lines,captures):
    require("Actual renderer: Vulkan" in lines and lines[-1]=="Fate Native Room GPU bootstrap exited cleanly." and
            any("Doorless project smoke: 168 runtime frames" in l for l in lines),"not a complete actual Vulkan native runtime")
    camera=original.numeric_frames(lines,"StreetCamera",8);sole=original.numeric_frames(lines,"Sole",20)
    require(all(r[1]==1 for r in camera),"follow camera disengaged")
    angles=[math.atan2(r[5]-r[2],r[7]-r[4])for r in camera]
    deltas=[math.remainder(b-a,math.tau)for a,b in zip(angles,angles[1:])]
    require(all(abs(d)<=.11 for d in deltas),"camera angle jump")
    sweep=sum(deltas[23:119])
    require(math.tau<sweep<math.tau+.6 and min(deltas[23:119])>.04,"camera did not wind continuously through one full turn")
    require(all(r[2]==1 and abs(r[3]-1.875)<.01 for r in sole[24:120]),"original signed physical 1.875m/s movement not grounded through orbit")
    held=sum(not sole[f][1] and abs(deltas[f-1])>.04 for f in range(24,120))
    require(held>=70,"camera stopped on held poses")
    require(30<=sum(r[1]for r in sole)<=36 and all(r[3]<.01 for r in sole[150:]),"pose cadence or stop failed")
    require(original.rows(lines,"StreetPoseCaptureResolution")==[["1280","720"]] and
            original.rows(lines,"StereoPoseCaptureResolution")==[["960","540","0.064"]],"unexpected original pose/stereo resolution or IPD")
    require(original.rows(lines,"StreetPoseCaptureSummary")==[["12","1"]] and
            original.rows(lines,"StereoPoseCaptureSummary")==[["24","1"]],"incomplete actual native mono/stereo capture")
    pose=original.rows(lines,"StreetPoseCapture");stereo=original.rows(lines,"StereoPoseCapture")
    require([int(r[0])for r in pose]==list(original.FRAMES) and
            [(int(r[0]),int(r[1]))for r in stereo]==[(f,i)for f in original.FRAMES for i in (0,1)],"wrong actual pose/stereo sample frames")
    require(original.rows(lines,"StereoEyeContent")==[[str(f),"0","1"]for f in original.FRAMES],"eye content invalid or unexpected blackout")
    pose_sha,pose_frames=original.raw_proof(captures/"pose.rgba",1280,720,pose)
    stereo_sha,stereo_frames=original.raw_proof(captures/"stereo.rgba",960,540,stereo)
    require(len(set(pose_frames))==12 and all(stereo_frames[i]!=stereo_frames[i+1]for i in range(0,24,2)),
            "duplicate mono or identical binocular eye images")
    degree=[math.degrees(angles[f]-angles[original.FRAMES[0]])%360 for f in original.FRAMES]
    six=[]
    for target in range(0,360,60):
        i=min(range(9),key=lambda j:abs(math.remainder(degree[j]-target,360)))
        require(abs(math.remainder(degree[i]-target,360))<=30,"six actual azimuth sectors not covered")
        six.append((original.FRAMES[i],degree[i],pose_frames[i]))
    require(len({f for f,_,_ in six})==6,"six actual views not independent")
    return {"actual_vulkan_orbit_stereo_pass":True,"degree_sweep":math.degrees(sweep),"camera_updates_held_pose":held,
            "max_camera_step_degree":math.degrees(max(map(abs,deltas))),"native_pose_images":12,"native_binocular_images":24,
            "stereo_ipd_m":.064,"pose_raw_sha256":pose_sha,"stereo_raw_sha256":stereo_sha,
            "six_actual_views":[{"frame":f,"azimuth_relative_deg":d,"raw_sha256":sha}for f,d,sha in six]}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("project","log","captures","receipt"):p.add_argument(name,type=Path)
    a=p.parse_args();require(not a.receipt.exists(),"new receipt required")
    expected=reviewed.signed_contracts(a.project);lines=a.log.read_text().splitlines()
    actual,rows=reviewed.parse_log(lines)
    require(all(set(actual[s])==set(expected[s])|{"schema","actor","landmark_vertices"} and
                reviewed.equivalent_signed_json({k:actual[s][k]for k in expected[s]},expected[s])for s in (0,1)),
            "actual reviewed fullrun trace does not bind exact signed source")
    # Only orbit/cloth/hand here; independent strict reviewed contact
    # verifier retains the actual full sole report and physical limits.
    cloth=cloth_metrics(lines);hand=hand_metrics(lines);orbit=orbit_metrics(lines,a.captures)
    expected_hand=expected_original_hand_triangles(a.project,expected)
    hand["independent_signed_source_triangles_per_side_slot"]=expected_hand
    if hand["actual_original_hand_probe_present"]:
        require(hand["indexed_triangles_per_side_slot"]==expected_hand,"actual bilateral hand triangles differ from exact signed source selection")
    result={"schema":"fate.native.reviewed-fullrun-orbit-cloth-receipt.v1",
            "actual_project_sha256":expected[0]["project_sha256"],"actual_character_sha256":expected[0]["character_sha256"],
            "actual_move_sha256":expected[0]["move_sha256"],"actual_runtime_log_sha256":reviewed.digest_file(a.log),
            "cloth":cloth,"hand":hand,"orbit":orbit,"reviewed_rolling_contact_separate":True,"visual_root_separate":True,
            "final_body_mesh_separate":True,"all_orbit_cloth_hand_gates_pass":bool(cloth["existing_cloth_contact_limits_pass"] and hand["hand_contact_pass"] is True),
            "artist_approved":False,"motion_admitted":False,"hardware_fps_accepted":False}
    with a.receipt.open("x")as f:json.dump(result,f,indent=2);f.write("\n")
    print(json.dumps(result,indent=2))
    require(result["all_orbit_cloth_hand_gates_pass"],"actual cloth failed or original hand audit not complete; orbit alone not technical acceptance")


if __name__=="__main__":main()
