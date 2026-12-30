"""Synthetic independent visual root verifier sensitivity; not actual run."""
import copy
import hashlib
import json
import math
from pathlib import Path
import struct
import sys
import tempfile

sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"authoring/character"))
import verify_reviewed_visual_root as v
import verify_reviewed_rolling_sole as sole


def require(x,msg):
    if not x:raise RuntimeError(msg)


def fixture_contract():
    profile={"version":1,"move_sha256":"1"*64,"keys":[[i/16,0.012*math.sin(2*math.pi*i/16)] for i in range(17)]}
    profile["keys"][-1][1]=profile["keys"][0][1]
    height=[[i/16,-.04+.02*math.cos(2*math.pi*i/16)] for i in range(17)]
    height[-1][1]=height[0][1]
    return {"schema":"fate.native.reviewed-visual-root-contract.v1","actor":"primary","project_sha256":"2"*64,
            "character_sha256":"3"*64,"move_sha256":"1"*64,"root_node":1,"root_name":"Fate_Root","parent_node":0,
            "parent_name":"Fate_HeadRig_v01","root_bind_model":v.IDENTITY,"parent_bind_model":v.IDENTITY,
            "lateral_profile":profile,"height_curve":height}


def rows(contract,offset):
    result=[];feet=[];shown=None;revision=0
    for frame in range(sole.FRAME_COUNT):
        live=(sole.f32((frame*.03125)%1),min(1.,max(0.,(frame-5)/15),max(0.,(160-frame)/15)),1 if 10<=frame<155 else 0)
        pub=frame%5==0
        if pub:shown=live;revision+=1
        # Independent synthetic fixture calculation on uniform 1/16 keys.
        phase,weight=shown[:2];i=min(15,int(16*phase));t=16*phase-i
        def expected(keys):return (keys[i][1]+t*(keys[i+1][1]-keys[i][1]))*weight
        x=expected(contract["lateral_profile"]["keys"]);y=expected(contract["height_curve"])
        actor_feet=[.025*frame,0.,.01*frame]
        yaw=.012*frame;c,s=math.cos(yaw),math.sin(yaw)
        model=[c,0,-s,0,0,1,0,0,s,0,c,0,*sole.add(actor_feet,offset),1]
        root=v.actual_root_pose(v.IDENTITY,x,y)
        common={"frame":frame,"shown_phase":shown[0],"shown_weight":shown[1],"shown_state":shown[2],
                "published":pub,"discontinuity":frame==0,"hitstop":False,"actor_model":model,
                "actor_feet":actor_feet,"pose_revision":revision}
        result.append(dict(common,schema="fate.native.reviewed-visual-root-pose.v1",actor="primary",
                           parent_pose=list(root),root_pose=list(root),root_world=sole.multiply(model,root),sampled_root_x=x,sampled_root_y=y))
        for side in (0,1):
            feet.append(dict(common,schema="fate.native.reviewed-sole-pivot.v1",actor="primary",side=side,live_phase=live[0],live_weight=live[1],live_state=live[2],
                             display_dt=sole.f32(1/60),turn_step_active=False,sprint_applied=False))
    return result,feet


def main():
    c=fixture_contract();offset=[0,-.02,0];r,s=rows(c,offset)
    good=v.evaluate(c,offset,r,s)
    require(good["reviewed_visual_root_pass"] and good["published"]==34 and good["held"]==134 and good["nonzero_lateral_frames"]>0,"actual root synthetic positive")
    # Use new data without shared references between families, so a forged
    # actual root/parent/actor does not accidentally alter the expected row.
    def reject(name,mut,why):
        a,b=copy.deepcopy(r),copy.deepcopy(s);mut(a,b)
        try:v.evaluate(c,offset,a,b)
        except ValueError as e:require(why in str(e),name+" wrong failure: "+str(e));return
        raise RuntimeError(name+" accepted malformed trace")
    for key,kind in (("root_pose","actual_root_model_pose"),("parent_pose","actual_parent_model_pose"),("root_world","world_composition")):
        a,b=copy.deepcopy(r),copy.deepcopy(s);a[30][key][12]+=.004
        m=v.evaluate(c,offset,a,b)
        require(not m["reviewed_visual_root_pass"] and any(x["kind"]==kind for x in m["failures"]),"forged actual "+key+" escaped")
    a,b=copy.deepcopy(r),copy.deepcopy(s)
    for q in (a[30],b[60],b[61]):q["actor_model"]=list(q["actor_model"]);q["actor_model"][12]+=.004
    a[30]["root_world"]=sole.multiply(a[30]["actor_model"],a[30]["root_pose"])
    m=v.evaluate(c,offset,a,b)
    require(not m["reviewed_visual_root_pass"] and any(x["kind"]=="physical_actor_translation" for x in m["failures"]),"visual root leaked into physical actor")
    reject("forged raw expected",lambda a,b:a[30].update(sampled_root_x=.2),"forged sampled")
    reject("forged root phase",lambda a,b:a[31].update(shown_phase=.9),"root/sole actual state mismatch")
    def held(a,b):
        for q in (a[31],b[62],b[63]):q["shown_phase"]=.9
    reject("same forged held phase across families",held,"held root source")
    def wrong_timing(a,b):
        for q in (b[60],b[61]):q["display_dt"]=.05
    reject("wrong actual timing",wrong_timing,"invalid actual 60Hz")
    def wrong_pub(a,b):
        for q in (a[31],b[62],b[63]):q["published"]=True
    reject("hidden publication",wrong_pub,"publication cadence")
    def overlay(a,b):
        b[60]["turn_step_active"]=b[61]["turn_step_active"]=True
    reject("unsupported turn overlay",overlay,"unsupported actual overlay")
    reject("missing actual row",lambda a,b:a.pop(30),"missing actual root")
    # Separate root family must never appear in old v1 rolling logs.
    wire=["ReviewedSoleContract,{}","ReviewedSoleContract,{}",v.ROOT_PREFIX+json.dumps(c)]
    for i in range(168):
        wire+=["ReviewedSolePivot,{}","ReviewedSolePivot,{}",v.POSE_PREFIX+json.dumps(r[i])]
    wire.append("ReviewedSoleTraceSummary,{}")
    v.parse_root(wire,True)
    old=[line for line in wire if not line.startswith((v.ROOT_PREFIX,v.POSE_PREFIX))]
    require(v.parse_root(old,False)==(None,[]),"optional X absent old family")
    for malformed,opt in ((wire,False),(wire[:-2]+wire[-1:],True),(old,True)):
        try:v.parse_root(malformed,opt)
        except ValueError:pass
        else:raise RuntimeError("malformed/extra root family accepted")
    v.match_root_contract(copy.deepcopy(c),c)
    for key,value in (("root_node",42),("parent_bind_model",v.actual_root_pose(v.IDENTITY,.01,0)),
                      ("move_sha256","0"*64)):
        dirty=copy.deepcopy(c);dirty[key]=value
        try:v.match_root_contract(dirty,c)
        except ValueError:pass
        else:raise RuntimeError("forged actual root contract accepted "+key)
    # Actual source signing logic exercised on a tiny synthetic node-wire
    # fixture, not a renderable or admitted model.
    with tempfile.TemporaryDirectory(prefix="fate-reviewed-root-unit-") as tmp:
        root=Path(tmp);raw=b"synthetic old Move"
        (root/"move.json").write_bytes(raw);move=hashlib.sha256(raw).hexdigest()
        nodes=[{"name":"Fate_HeadRig_v01","children":[1]},{"name":"Fate_Root"},{"name":"Fate_Foot.L"},{"name":"Fate_Foot.R"}]
        chunk=json.dumps({"nodes":nodes},separators=(",",":")).encode();chunk+=b" "*((-len(chunk))%4)
        glb=struct.pack("<4sIIII",b"glTF",2,20+len(chunk),len(chunk),0x4e4f534a)+chunk
        (root/"body.glb").write_bytes(glb);(root/"material.json").write_text("{}")
        (root/"body.asset.json").write_text(json.dumps({"runtime":{"entry":"body.glb","sha256":sole.sha_bytes(glb)}}))
        chains={}
        for side,name in enumerate(("left","right")):
            chains[name]={"nodes":["hip","knee","Fate_Foot."+("L" if side==0 else "R")],
                          "phase":[0,.4,.015] if side==0 else [.5,.9,.015],"max_correction_m":.08,
                          "max_planted_slip_mps":.12,"max_support_edge_slip_mps":.6,
                          "contact_pivot":{"version":1,"coordinate_space":"ankle_rest_local_m","sole_material":"synthetic",
                                           "move_sha256":move,"heel_flat_toe_local_m":{"heel":[0,0,-.08],"flat":[0,0,0],"toe":[0,0,.1]},
                                           "stance_keys":[[0,0],[.5,1],[1,2]]}}
        profile=copy.deepcopy(c["lateral_profile"]);profile["move_sha256"]=move
        loc={"move":{"path":"move.json","sha256":move},"walk_support":chains,"walk_cycle_meters":1.2,
             "reviewed_move_visual_root_x_curve":profile,"move_visual_root_y_curve":c["height_curve"]}
        doc={"character":{"binding":"player","asset_manifest":"body.asset.json","material_profile":{"path":"material.json","sha256":sole.digest_file(root/"material.json")},
                          "position_meters":[0,-.02,0],"presentation_pose_hz":12,"locomotion":loc}}
        project=root/"fixture.project.json";project.write_text(json.dumps(doc))
        expected=sole.signed_contracts(project);contract,off=v.signed_root_contract(project,expected)
        require(contract["root_node"]==1 and contract["parent_node"]==0 and off==[0,-.02,0],"source derived actual root/parent and offset")
        # Positive profile source changes are not deduced from raw trace values.
        for bad,why in ((dict(profile,move_sha256="0"*64),"exact signed Move"),(dict(profile,keys=profile["keys"][:-1]),"17 exact"),
                        (dict(profile,keys=[[0,.021]]+profile["keys"][1:]),"bounded displacement")):
            dirty=copy.deepcopy(doc);dirty["character"]["locomotion"]["reviewed_move_visual_root_x_curve"]=bad
            project.write_text(json.dumps(dirty))
            try:v.signed_root_contract(project,sole.signed_contracts(project))
            except ValueError as e:require(why in str(e),"wrong signed root rejection")
            else:raise RuntimeError("bad signed root profile admitted")
        dirty=copy.deepcopy(doc);dirty["character"]["locomotion"].pop("reviewed_move_visual_root_x_curve")
        project.write_text(json.dumps(dirty))
        require(v.signed_root_contract(project,sole.signed_contracts(project))==(None,None),"old reviewed rolling no X preserved")
    print("Synthetic signed visual-root verifier: 34 published/134 held, independently sampled X/Y, model/parent/world and physical actor separation PASS; forged pose/phase/timing/overlay/curve/family rejected. No actual native motion or art approval.")


if __name__=="__main__":main()
