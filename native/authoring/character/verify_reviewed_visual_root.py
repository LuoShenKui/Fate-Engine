#!/usr/bin/env python3
"""Independent optional reviewed model-space X/Y root presentation audit.

This does not alter rolling sole v1 acceptance. Model-space displacement is
not physical root motion: actual actor position remains feet + signed offset.
The selected signed curve is independently sampled at the actual exposed
Move phase and blend weight, not the live held phase or emitter's expectation.
"""
import argparse
import json
import math
import struct
from pathlib import Path

import verify_reviewed_rolling_sole as sole

IDENTITY=[1,0,0,0,0,1,0,0,0,0,1,0,0,0,0,1]
ROOT_PREFIX="ReviewedVisualRootContract,"
POSE_PREFIX="ReviewedVisualRootPose,"
TOL=sole.COORD_TOLERANCE_M
require=sole.require


def matrix_close(a,b,tol=TOL):
    return all(abs(x-y)<=tol for x,y in zip(a,b))


def validate_curves(profile,height,move):
    require(type(profile) is dict and set(profile)=={"version","move_sha256","keys"} and
            type(profile["version"]) is int and profile["version"]==1 and profile["move_sha256"]==move,
            "reviewed lateral profile does not match exact signed Move")
    for keys,limit in ((profile["keys"],sole.f32(.02)),(height,sole.f32(.25))):
        require(type(keys) is list and len(keys)==17,"reviewed X/Y requires 17 exact common phase keys")
        for i,key in enumerate(keys):
            sole.vector(key,2)
            require(key[0]==i/16 and abs(sole.f32(key[1]))<=limit,"invalid reviewed uniform phase or bounded displacement")
        require(keys[0][1]==keys[-1][1],"reviewed root curve must be periodic")


def glb_nodes(path):
    with path.open("rb") as f:
        head=f.read(20);require(len(head)==20,"short signed GLB")
        magic,version,total,n,kind=struct.unpack("<4sIIII",head)
        require(magic==b"glTF" and version==2 and total==path.stat().st_size and kind==0x4e4f534a and 0<n<=total-20,
                "invalid signed GLB node metadata")
        return sole.strict_json(f.read(n).decode("utf-8"))["nodes"]


def node_matrix(n):
    if "matrix" in n:
        require(not any(k in n for k in ("translation","rotation","scale")),"mixed signed matrix/TRS")
        return sole.affine_matrix(n["matrix"])
    x,y,z,w=sole.vector(n.get("rotation",[0,0,0,1]),4)
    require(abs(math.hypot(x,y,z,w)-1)<=1e-6,"invalid signed node quaternion")
    sx,sy,sz=sole.vector(n.get("scale",[1,1,1]),3)
    tx,ty,tz=sole.vector(n.get("translation",[0,0,0]),3)
    return sole.affine_matrix([(1-2*(y*y+z*z))*sx,2*(x*y+z*w)*sx,2*(x*z-y*w)*sx,0,
          2*(x*y-z*w)*sy,(1-2*(x*x+z*z))*sy,2*(y*z+x*w)*sy,0,
          2*(x*z+y*w)*sz,2*(y*z-x*w)*sz,(1-2*(x*x+y*y))*sz,0,tx,ty,tz,1])


def signed_root_contract(project,expected_sole):
    raw=sole.strict_json(project.read_bytes());actor=raw["character"];loc=actor["locomotion"]
    if "reviewed_move_visual_root_x_curve" not in loc:return None,None
    require(actor["binding"]=="player" and actor.get("presentation_pose_hz")==12 and
            "presentation_pose_hz_by_state" not in actor and sole.number(loc.get("walk_cycle_meters")) and loc["walk_cycle_meters"]>0,
            "reviewed visual root only supports calibrated fixed12 player")
    profile=loc["reviewed_move_visual_root_x_curve"];height=loc["move_visual_root_y_curve"]
    move=expected_sole[0]["move_sha256"];validate_curves(profile,height,move)
    manifest=sole.local_file(project.parent,actor["asset_manifest"])
    runtime=sole.strict_json(manifest.read_bytes())["runtime"]
    model=sole.local_file(manifest.parent,runtime["entry"])
    require(sole.digest_file(model)==expected_sole[0]["character_sha256"],"signed root runtime changed")
    nodes=glb_nodes(model)
    def unique(name):
        matches=[i for i,n in enumerate(nodes) if n.get("name")==name]
        require(len(matches)==1,"signed root/parent missing or ambiguous");return matches[0]
    r=unique("Fate_Root");p=unique("Fate_HeadRig_v01")
    parents={}
    for i,n in enumerate(nodes):
        for c in n.get("children",[]):
            require(type(c) is int and 0<=c<len(nodes) and c not in parents,"ambiguous signed node parent")
            parents[c]=i
    require(parents.get(r)==p,"signed root is not direct armature child")
    def bind(i,seen):
        require(i not in seen,"cycle in signed root ancestry")
        m=node_matrix(nodes[i]);parent=parents.get(i)
        return m if parent is None else sole.multiply(bind(parent,seen|{i}),m)
    rb,pb=bind(r,set()),bind(p,set())
    require(matrix_close(rb,IDENTITY,1e-5) and matrix_close(pb,IDENTITY,1e-5),"unsupported nonidentity signed original rig bind")
    contract={"schema":"fate.native.reviewed-visual-root-contract.v1","actor":"primary",
              "project_sha256":expected_sole[0]["project_sha256"],"character_sha256":expected_sole[0]["character_sha256"],
              "move_sha256":move,"root_node":r,"root_name":"Fate_Root","parent_node":p,"parent_name":"Fate_HeadRig_v01",
              "root_bind_model":rb,"parent_bind_model":pb,"lateral_profile":profile,"height_curve":height}
    return contract,sole.vector(actor.get("position_meters",[0,0,0]),3)


def parse_root(lines,opted_in):
    # Preserve old reviewed sole wire order. A root row is additional only
    # after its two actual foot rows, never a substitute or missing frame.
    root=None;rows=[];steps=0;sole_seen=0;summary=False
    for line in lines:
        if line.startswith("ReviewedSoleContract,"):
            require(root is None and steps==0 and not summary,"late sole contract")
            sole_seen+=1
        elif line.startswith(ROOT_PREFIX):
            require(opted_in and root is None and sole_seen==2 and steps==0 and not summary,"unexpected/duplicate/late root contract")
            root=sole.strict_json(line.split(",",1)[1])
        elif line.startswith("ReviewedSolePivot,"):
            require(not summary and (not opted_in or (root is not None and steps==2*len(rows) or
                    root is not None and steps==2*len(rows)+1)),"invalid root/sole frame order")
            steps+=1
        elif line.startswith(POSE_PREFIX):
            require(opted_in and root is not None and not summary and steps==2*(len(rows)+1),"unexpected/missing/reordered root sample")
            rows.append(sole.strict_json(line.split(",",1)[1]))
        elif line.startswith("ReviewedSoleTraceSummary,"):
            require(not summary and steps==sole.FRAME_COUNT*2 and (not opted_in or len(rows)==sole.FRAME_COUNT),"incomplete root schedule")
            summary=True
    require(summary and (root is not None and len(rows)==sole.FRAME_COUNT if opted_in else root is None and not rows),
            "missing/extra reviewed visual root family")
    return root,rows


def match_root_contract(actual,expected):
    require(type(actual) is dict and set(actual)==set(expected),"unknown actual visual root contract fields")
    for k in expected:
        require(matrix_close(sole.affine_matrix(actual[k]),expected[k]) if k in ("root_bind_model","parent_bind_model") else
                sole.equivalent_signed_json(actual[k],expected[k]),"actual root contract differs from signed source: "+k)


def sample_curve(keys,phase,weight):
    # Independent scalar piecewise linear interpolation of signed keys.
    # No use of the recorder's sampled expected root values.
    for a,b in zip(keys,keys[1:]):
        if phase<=b[0]:
            return ((1-(phase-a[0])/(b[0]-a[0]))*a[1]+((phase-a[0])/(b[0]-a[0]))*b[1])*weight
    return keys[-1][1]*weight


def actual_root_pose(bind,x,y):
    out=list(bind);out[12]+=x;out[13]+=y;return out


def yaw_only(a):
    return (abs(a[1])<=TOL and abs(a[4])<=TOL and abs(a[5]-1)<=TOL and abs(a[6])<=TOL and abs(a[9])<=TOL and
            abs(a[0]-a[10])<=TOL and abs(a[2]+a[8])<=TOL and abs(a[0]*a[0]+a[2]*a[2]-1)<=TOL)


def evaluate(contract,offset,rows,sole_rows):
    require(len(rows)==sole.FRAME_COUNT and len(sole_rows)==2*sole.FRAME_COUNT,"missing actual root/sole rows")
    validate_curves(contract["lateral_profile"],contract["height_curve"],contract["move_sha256"])
    clock=0.;last_exposure=None;previous=None;published_count=0;held_count=0;nonzero_x=0;blend=0;failures=[]
    stats={k:0. for k in ("sample_x_error_m","sample_y_error_m","root_translation_error_m","parent_translation_error_m",
                           "root_matrix_component_error","parent_matrix_component_error","world_matrix_component_error",
                           "physical_actor_translation_error_m","held_root_matrix_component_error")}
    for frame,row in enumerate(rows):
        left,right=sole_rows[2*frame:2*frame+2]
        require(set(row)=={"schema","frame","actor","pose_revision","shown_phase","shown_weight","shown_state","published","discontinuity",
                 "hitstop","actor_model","parent_pose","root_pose","root_world","actor_feet","sampled_root_x","sampled_root_y"} and
                row["schema"]=="fate.native.reviewed-visual-root-pose.v1" and row["actor"]=="primary" and
                type(row["frame"]) is int and row["frame"]==frame,"invalid/unknown actual root pose schema or frame")
        require(left["frame"]==right["frame"]==frame and left["side"]==0 and right["side"]==1 and
                left["schema"]==right["schema"]=="fate.native.reviewed-sole-pivot.v1" and left["actor"]==right["actor"]=="primary",
                "invalid actual sole frame join or provenance")
        sole.require_bool(row["discontinuity"])
        keys=("shown_phase","shown_weight","shown_state","published","discontinuity","hitstop","actor_model","actor_feet","pose_revision")
        for k in keys:require(row[k]==left[k]==right[k],"root/sole actual state mismatch: "+k)
        for k in ("hitstop","turn_step_active","sprint_applied"):
            require(left[k] is False and right[k] is False,"unsupported actual overlay: "+k)
        dt=left["display_dt"]
        require(sole.number(dt) and abs(dt-1/60)<=1e-6 and dt==right["display_dt"],"invalid actual 60Hz presentation timing")
        exposure=int(clock*12+1e-6);published=last_exposure is None or exposure!=last_exposure
        require(type(row["published"]) is bool and row["published"]==published,"actual fixed12 publication cadence mismatch")
        clock+=dt;last_exposure=exposure
        require(type(row["pose_revision"]) is int and row["pose_revision"]>=0 and
                (previous is None or row["pose_revision"]>=previous["pose_revision"]),"decreasing actual root pose revision")
        shown=sole.optional_phase_weight(row["shown_phase"],row["shown_weight"])
        live=sole.optional_phase_weight(left["live_phase"],left["live_weight"])
        require(shown==(row["shown_state"] is not None) and live==(left["live_state"] is not None),"partial absent actual root sample state")
        require(not live or (type(left["live_state"]) is int and 0<=left["live_state"]<=3),"invalid actual live root motion state")
        for k in ("live_phase","live_weight","live_state"):
            require(left[k]==right[k],"cross-foot live sample mismatch")
        if published:
            published_count+=1
            require(all(row["shown_"+k]==left["live_"+k] for k in ("phase","weight","state")),"published root does not use live sample")
        else:
            held_count+=1
            require(previous is not None and all(row[k]==previous[k] for k in ("shown_phase","shown_weight","shown_state")),
                    "held root source phase/weight/state changed")
        if shown:
            phase,weight=row["shown_phase"],row["shown_weight"]
            require(type(row["shown_state"]) is int and 0<=row["shown_state"]<=3,"invalid shown root motion state")
            x=sample_curve(contract["lateral_profile"]["keys"],phase,weight);y=sample_curve(contract["height_curve"],phase,weight)
            for k,v in (("x",x),("y",y)):
                claimed=row["sampled_root_"+k]
                require(sole.number(claimed),"missing sampled root expectation")
                stats["sample_"+k+"_error_m"]=max(stats["sample_"+k+"_error_m"],abs(claimed-v))
                require(abs(claimed-v)<=TOL,"forged sampled signed root "+k)
            nonzero_x+=abs(x)>TOL;blend+=0<weight<1
        else:
            require(row["sampled_root_x"] is None and row["sampled_root_y"] is None,"absent sample invented expected root")
            x=y=0.
        model=sole.affine_matrix(row["actor_model"]);root=sole.affine_matrix(row["root_pose"])
        parent=sole.affine_matrix(row["parent_pose"]);world=sole.affine_matrix(row["root_world"])
        feet=sole.vector(row["actor_feet"],3)
        require(yaw_only(model),"actor model contains unsupported pitch/roll/scale")
        actor_error=sole.norm(sole.subtract(model[12:15],sole.add(feet,offset)))
        stats["physical_actor_translation_error_m"]=max(stats["physical_actor_translation_error_m"],actor_error)
        if actor_error>TOL:failures.append({"frame":frame,"kind":"physical_actor_translation","error_m":actor_error})
        for name,m,expected in (("root",root,actual_root_pose(contract["root_bind_model"],x,y)),
                                ("parent",parent,actual_root_pose(contract["parent_bind_model"],x,y))):
            err=sole.norm(sole.subtract(m[12:15],expected[12:15]));component=max(abs(a-b) for a,b in zip(m,expected))
            stats[name+"_translation_error_m"]=max(stats[name+"_translation_error_m"],err)
            stats[name+"_matrix_component_error"]=max(stats[name+"_matrix_component_error"],component)
            if err>TOL or component>TOL:failures.append({"frame":frame,"kind":"actual_"+name+"_model_pose","translation_error_m":err,"matrix_component_error":component})
        composed=sole.multiply(model,root);err=max(abs(a-b) for a,b in zip(world,composed))
        stats["world_matrix_component_error"]=max(stats["world_matrix_component_error"],err)
        if err>TOL:failures.append({"frame":frame,"kind":"world_composition","matrix_component_error":err})
        if not published:
            err=max(abs(a-b) for a,b in zip(root,previous["root_pose"]))
            stats["held_root_matrix_component_error"]=max(stats["held_root_matrix_component_error"],err)
            if err>TOL:failures.append({"frame":frame,"kind":"held_actual_root","matrix_component_error":err})
        previous=row
    require(published_count==34 and held_count==134 and nonzero_x>0 and blend>0,"missing actual fixed12 root/blend coverage")
    return {"frames":len(rows),"published":published_count,"held":held_count,"nonzero_lateral_frames":nonzero_x,
            "blended_frames":blend,"maximum_errors":stats,"failures":failures,"reviewed_visual_root_pass":not failures}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("project","log","receipt"):p.add_argument(name,type=Path)
    a=p.parse_args();require(not a.receipt.exists(),"receipt path must be new")
    expected_sole=sole.signed_contracts(a.project);expected,offset=signed_root_contract(a.project,expected_sole)
    lines=a.log.read_text().splitlines()
    require(any("Doorless project smoke: 168 runtime frames" in x for x in lines) and
            "Fate Native Room GPU bootstrap exited cleanly." in lines,"actual complete native runtime not verified")
    actual_sole,sole_rows=sole.parse_log(lines)
    require(all(set(actual_sole[s])==set(expected_sole[s])|{"schema","actor","landmark_vertices"} and
                sole.equivalent_signed_json({k:actual_sole[s][k] for k in expected_sole[s]},expected_sole[s]) for s in (0,1)),
            "actual reviewed sole signatures do not match exact signed original")
    actual,rows=parse_root(lines,expected is not None)
    result={"schema":"fate.native.reviewed-visual-root-receipt.v1","root_opt_in":expected is not None,
            "actual_project_sha256":expected_sole[0]["project_sha256"],"actual_character_sha256":expected_sole[0]["character_sha256"],
            "actual_move_sha256":expected_sole[0]["move_sha256"],"actual_runtime_log_sha256":sole.digest_file(a.log),
            "reviewed_visual_root_pass":None,"artist_approved":False,"motion_admitted":False}
    if expected is not None:
        match_root_contract(actual,expected)
        result.update(evaluate(expected,offset,rows,sole_rows))
    else:result["scope"]="optional X absent, no visual root family; original sole gate independent and unchanged"
    with a.receipt.open("x") as f:json.dump(result,f,indent=2);f.write("\n")
    print(json.dumps(result,indent=2))
    require(result["reviewed_visual_root_pass"] is not False,"actual final reviewed visual root differs from independently signed exposure")


if __name__=="__main__":main()
