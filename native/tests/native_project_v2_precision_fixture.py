#!/usr/bin/env python3
"""Real independent signed scene clip precision audit, no runtime admission."""
import copy
import hashlib
import importlib.util
import json
import math
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

PIN="4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a"
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def dump(p,x):p.write_text(json.dumps(x,sort_keys=True,indent=2)+"\n",encoding="utf-8")
def inventory(root):return {p.relative_to(root).as_posix():sha(p) for p in root.rglob("*") if p.is_file()}
def call(exe,project,expected,want=None):
    before=inventory(project.parent)
    r=subprocess.run([str(exe),"audit",str(project),expected],capture_output=True,text=True,timeout=30)
    assert inventory(project.parent)==before,"unexpected audit write"
    if want:
        assert r.returncode==1 and want in r.stderr,(want,r.returncode,r.stdout,r.stderr)
        return
    assert r.returncode==0,(r.returncode,r.stdout,r.stderr)
    return json.loads(r.stdout)

def analytical(receipt):
    # Independent fixed fixture witness, not inferred from the audit output.
    logical=["TechnicalMesh","Chassis","GraspA","GraspA_End","GraspB","GraspB_End","GraspC","GraspC_End",
        "GraspD","GraspD_End","TailPivot","TailLink","TailEnd","WingA","WingA_Ray1","WingA_Ray2","WingB","WingB_Ray1","WingB_Ray2"]
    actual_to_logical=[0,1,13,8,3,16,10,4,14,2,18,5,6,12,15,7,9,17,11]
    parent=[None,None,1,2,1,4,1,6,1,8,1,10,11,1,13,13,1,16,16]
    local=[(0,0,0),(0,0,0),(-.75,.5,0),(-.5,0,.125),(.75,.5,0),(.5,0,.125),
           (-.625,-.5,0),(-.5,0,-.125),(.625,-.5,0),(.5,0,-.125),
           (0,-.75,-.25),(0,-.375,-.25),(0,-.375,-.25),
           (-.875,.75,-.125),(-.625,.375,0),(-.625,.0625,-.25),(.875,.75,-.125),(.625,.375,0),(.625,.0625,-.25)]
    add=lambda a,b:[x+y for x,y in zip(a,b)]
    sub=lambda a,b:[x-y for x,y in zip(a,b)]
    mul=lambda a,w:[x*w for x in a]
    diff=lambda a,b:max(abs(x-y) for x,y in zip(a,b,strict=True))
    world=[]
    for i,x in enumerate(local):world.append(add(world[parent[i]],x) if parent[i] is not None else list(x))
    assert receipt["node_names"]==[logical[n] for n in actual_to_logical]
    assert receipt["resolved_track_nodes"]==["TailPivot"] and receipt["sample_vertex_count"]==54
    tail={10,11,12}
    neutral_pose=None;neutral_skin=None
    max_matrix=max_skin=max_raw_unrelated=0.;checks=moved=0
    for frame,t in zip(receipt["samples"],[0,.25,.5,.75,1],strict=True):
        assert frame["seconds"]==t and len(frame["pose"])==19 and len(frame["skin"])==1
        row=frame["skin"][0];assert row["stream"]==0 and row["skin"]==0 and len(row["positions"])==54
        pose=frame["pose"];skin=row["positions"]
        if neutral_pose is None:neutral_pose=pose;neutral_skin=skin
        angle=math.pi*.5 if t==.5 else math.pi*.25 if t in (.25,.75) else 0.
        def transform(n,v):
            if n not in tail:return v
            x,y,z=sub(v,world[10])
            return add(world[10],[math.cos(angle)*x-math.sin(angle)*y,math.sin(angle)*x+math.cos(angle)*y,z])
        for i,n in enumerate(actual_to_logical):
            expected=[1.,0,0,0,0,1.,0,0,0,0,1.,0,*transform(n,world[n]),1.]
            if n in tail:expected[0]=expected[5]=math.cos(angle);expected[1]=math.sin(angle);expected[4]=-math.sin(angle)
            assert all(math.isfinite(x) for x in pose[i])
            err=diff(pose[i],expected);max_matrix=max(max_matrix,err);assert err<=3e-4
            if n not in tail or angle==0:
                assert pose[i]==neutral_pose[i]
        frame_moved=0
        for i in range(54):
            owner=i//3+1;other=parent[owner] or owner;k=i%3
            raw=add(world[owner],((.02,.01,0),(.30,.03,0),(.06,.20,0))[k])
            weighted=k==1 and owner!=other
            expected=add(mul(transform(owner,raw),.5),mul(transform(other,raw),.5)) if weighted else transform(owner,raw)
            assert all(math.isfinite(x) for x in skin[i])
            err=diff(skin[i],expected);max_skin=max(max_skin,err);assert err<=3e-4
            related=owner in tail or (weighted and other in tail)
            if not related:
                assert skin[i]==neutral_skin[i]
                rawerr=diff(skin[i],raw);max_raw_unrelated=max(max_raw_unrelated,rawerr);assert rawerr<=1e-5
            if angle==0:assert skin[i]==neutral_skin[i]
            if related and diff(skin[i],neutral_skin[i])>1e-5:frame_moved+=1
            checks+=1
        assert (frame_moved==0 if angle==0 else frame_moved>0)
        moved+=frame_moved
    assert checks==270 and moved>0
    return {"checks":checks,"moved_vertex_samples":moved,"matrix_max_component":max_matrix,
            "skin_max_component_m":max_skin,"raw_unrelated_max_component_m":max_raw_unrelated,
            "strict_raw_oracle_pass":True,"exact_unrelated_and_loop_return":True}

def main(repo,exe):
    with tempfile.TemporaryDirectory(prefix="fate-v2-precision-") as d:
        root=Path(d).resolve();gen=root/"generated"
        subprocess.run([sys.executable,"-B",str(repo/"native/tests/make_nonhuman_rig_fixture.py"),str(gen)],check=True,timeout=15)
        asset=gen/"nonhuman.glb";assert sha(asset)==PIN
        for name in ("navigation.asset.json","navigation_ring.glb"):shutil.copyfile(repo/"native/fixtures"/name,root/name)
        dump(root/"recipe.json",{"version":1,"id":"generic-rig-technical-room","steps":[]})
        dump(root/"lock.json",{"version":1,"packages":[]})
        manifest=root/"actor.asset.json";dump(manifest,{"asset":{"id":"fate.technical.nonhuman.v1","type":"CharacterAsset","version":"0.1.0"},
            "runtime":{"format":"glb","entry":"generated/nonhuman.glb","sha256":PIN},
            "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},"dependencies":[],
            "license":{"id":"MIT","redistribution":True},"provenance":{"author":"Fate Engine","source":"original generated technical fixture"}})
        material=root/"material.json";dump(material,{"version":1,"materials":{"GenericTechnical":{"semantic":"Generic"}}})
        motion=root/"motion.json";clip={"version":1,"duration_seconds":1,"tracks":[{"node":"TailPivot","rotation_xyzw":
            [[0,0,0,0,1],[.5,0,0,math.sqrt(.5),math.sqrt(.5)],[1,0,0,0,1]]}]};dump(motion,clip)
        # Same original v1 signed clip payload and scene, explicit different
        # reviewed outer profile. No metadata added to the old v1 file.
        names=["generated/nonhuman.glb","navigation.asset.json","navigation_ring.glb","recipe.json","lock.json",
               "actor.asset.json","material.json","motion.json"]
        doc={"version":2,"profile":"authored-precision-scene-clip","recipe":"recipe.json","brick_lockfile":"lock.json",
             "asset_manifest":"navigation.asset.json","dependency_sha256":{n:sha(root/n) for n in names},
             "character":{"asset_manifest":"actor.asset.json","asset_manifest_sha256":sha(manifest),
                 "position_meters":[2,0,0],"binding":"scene","material_profile":{"path":"material.json","sha256":sha(material)},
                 "motion":{"path":"motion.json","sha256":sha(motion)},"presentation_pose_hz":12}}
        project=root/"project.json";dump(project,doc);reviewed=sha(project);baseline=inventory(root)
        receipt=call(exe,project,reviewed)
        wrong_owner=subprocess.run([str(exe),"physical-owner",str(project),reviewed],capture_output=True,text=True,timeout=30)
        assert wrong_owner.returncode==1 and "Verified physical scene owner requires humanoid-routed-physical profile" in wrong_owner.stderr
        assert inventory(root)==baseline
        assert receipt["profile"]=="authored-precision-scene-clip" and receipt["sampler"]=="authored-precision"
        assert receipt["production_admitted"] is False and receipt["project_sha256"]==reviewed
        assert receipt["dependency_sha256"]==doc["dependency_sha256"] and receipt["manifest_sha256"]==sha(manifest)
        assert receipt["glb_sha256"]==PIN and receipt["motion_sha256"]==sha(motion) and receipt["material_sha256"]==sha(material)
        report=analytical(receipt)
        assert call(exe,project,reviewed)==receipt
        negatives=[]
        def invalid(label,change,want):
            x=copy.deepcopy(doc);change(x);dump(project,x)
            try:call(exe,project,sha(project),want)
            finally:dump(project,doc)
            negatives.append(label)
        def change_file(label,file,change,bind,want):
            previous=file.read_bytes();x=copy.deepcopy(doc);change(file);x["dependency_sha256"][file.relative_to(root).as_posix()]=sha(file)
            bind(x,sha(file));dump(project,x)
            try:call(exe,project,sha(project),want)
            finally:file.write_bytes(previous);dump(project,doc)
            negatives.append(label)
        invalid("unknown profile",lambda x:x.update(profile="unreviewed"),"Unsupported Project v2 profile")
        invalid("player",lambda x:x["character"].update(binding="player"),"requires one scene-bound actor")
        invalid("extra actor",lambda x:x.update(additional_actors=[]),"unsupported member")
        for field,value in (("locomotion",{}),("route_goal_meters",[1,0,0]),("identity_profile",{}),
                            ("secondary_spring_roots",[]),("clip_hitstop",{}),("sampling_mode","compressed")):
            invalid("unsupported "+field,lambda x:x["character"].update({field:value}),"unsupported member")
        invalid("wrong manifest digest",lambda x:x["character"].update(asset_manifest_sha256="0"*64),"V2 Character manifest checksum mismatch")
        invalid("wrong material digest",lambda x:x["character"]["material_profile"].update(sha256="0"*64),"Character material profile checksum mismatch")
        invalid("wrong motion digest",lambda x:x["character"]["motion"].update(sha256="0"*64),"Character motion checksum mismatch")
        invalid("omitted dependency",lambda x:x["dependency_sha256"].pop("motion.json"),"undeclared dependency")
        invalid("digest nonstring",lambda x:x["character"]["motion"].update(sha256=1),"invalid signed file reference")
        setclip=lambda x,h:x["character"]["motion"].update(sha256=h)
        for label,change,want in (
            ("wrong node",lambda x:x["tracks"][0].update(node="MissingTail"),"Character motion node must resolve uniquely"),
            ("unknown track field",lambda x:x["tracks"][0].update(ignored=True),"unsupported member"),
            ("unknown clip field",lambda x:x.update(ignored=True),"unsupported member"),
            ("noninteger motion version",lambda x:x.update(version=1.0),"exact v1 source shape"),
            ("invalid quaternion",lambda x:x["tracks"][0]["rotation_xyzw"][1].__setitem__(4,0),"unit quaternion")):
            bad=copy.deepcopy(clip);change(bad)
            change_file(label,motion,lambda p:dump(p,bad),setclip,want)
        change_file("duplicate clip JSON",motion,lambda p:p.write_text(p.read_text().replace('"version": 1','"version": 1, "version": 1')),setclip,"duplicate JSON member")
        change_file("unsupported material capability",material,
            lambda p:dump(p,{"version":1,"materials":{"GenericTechnical":{"semantic":"Generic","garment_contact":{}}}}),
            lambda x,h:x["character"]["material_profile"].update(sha256=h),"unsupported member")
        change_file("player spawn Recipe",root/"recipe.json",lambda p:dump(p,{"version":1,"id":"x","steps":[],"player_spawn_meters":[0,0,0]}),
            lambda x,h:None,"unsupported member")
        change_file("nonempty locked Brick",root/"lock.json",lambda p:dump(p,{"version":1,"packages":[{}]}),
            lambda x,h:None,"empty Brick lock")
        raw=motion.read_bytes();motion.write_bytes(raw+b" ")
        try:call(exe,project,reviewed,"Character motion checksum mismatch")
        finally:motion.write_bytes(raw)
        negatives.append("actual clip byte tamper")
        changed=copy.deepcopy(doc);changed["character"]["position_meters"]=[3,0,0];dump(project,changed)
        try:call(exe,project,reviewed,"reviewed Project digest mismatch")
        finally:dump(project,doc)
        negatives.append("unreviewed outer change")
        spec=importlib.util.spec_from_file_location("native_stage",repo/"native/stage_native_project.py")
        stage=importlib.util.module_from_spec(spec);spec.loader.exec_module(stage)
        output=root/"forbidden-bundle"
        try:stage.stage(root,project,exe,root/"absent-kernel",output,verify=False)
        except ValueError as err:assert "Project v2 is review-only" in str(err)
        else:raise AssertionError("V2 precision was staged")
        assert not output.exists()
        negatives.append("ordinary stage refusal before output")
        assert inventory(root)==baseline and call(exe,project,reviewed)==receipt
        # Avoid dumping full pose arrays in logs; their exact receipt digest and
        # cold equality retain the source witness independently.
        print(json.dumps({"test":"actual signed authored precision scene clip audit","profile":receipt["profile"],
            "sampler":receipt["sampler"],"pose_skin_sha256":receipt["pose_skin_sha256"],"project_sha256":reviewed,
            "dependency_sha256":receipt["dependency_sha256"],"analytical":report,"negative_cases":negatives,
            "cold_exact":True,"source_unchanged":True,"production_admitted":False,"art_accepted":False},sort_keys=True))
if __name__=="__main__":
    main(*(Path(x).resolve() for x in sys.argv[1:]))
