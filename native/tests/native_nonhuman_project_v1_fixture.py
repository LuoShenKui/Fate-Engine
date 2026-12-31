#!/usr/bin/env python3
"""Existing tiny generated technical rig -> signed v1 Project -> relocated
closure with real NativeBundle/loader/Ozz CPU verifier. No playable runtime."""
import copy
import hashlib
import importlib.util
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

PIN="4e955c58f0e8e2e7b338be8c5b2216fe89f1286a3abe984005adc7d09335fd5a"
def sha(path):
    with path.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
def dump(path,value):
    path.write_text(json.dumps(value,sort_keys=True,indent=2)+"\n",encoding="utf-8")
def inventory(root):return {p.relative_to(root).as_posix():sha(p) for p in root.rglob("*") if p.is_file()}
def run(exe,*args,want=None):
    r=subprocess.run([str(exe),*map(str,args)],capture_output=True,text=True,timeout=30)
    if want:
        assert r.returncode==1 and want in r.stderr,(args,want,r.stdout,r.stderr)
        return
    assert r.returncode==0,(args,r.stdout,r.stderr)
    return json.loads(r.stdout)
def main(repo,verifier,kernel,legacy_diagnostic=False):
    fixture=repo/"native/tests/make_nonhuman_rig_fixture.py"
    spec=importlib.util.spec_from_file_location("fate_stage",repo/"native/stage_native_project.py")
    stage=importlib.util.module_from_spec(spec);spec.loader.exec_module(stage)
    original_kernel_sha=sha(kernel)
    # No full runtime copies; only tiny dedicated verifier and existing kernel.
    with tempfile.TemporaryDirectory(prefix="fate-nonhuman-v1-") as d:
        root=Path(d).resolve();src=root/"source";src.mkdir()
        gen=src/"generated"
        subprocess.run([sys.executable,"-B",str(fixture),str(gen)],check=True,timeout=15)
        asset=gen/"nonhuman.glb";assert sha(asset)==PIN
        files=repo/"native/fixtures"
        for name in ("navigation.asset.json","navigation_ring.glb"):shutil.copyfile(files/name,src/name)
        dump(src/"recipe.json",{"version":1,"id":"generic-rig-technical-room","steps":[]})
        dump(src/"lock.json",{"version":1,"packages":[]})
        manifest=src/"actor.asset.json"
        dump(manifest,{"asset":{"id":"fate.technical.nonhuman.v1","type":"CharacterAsset","version":"0.1.0"},
            "runtime":{"format":"glb","entry":"generated/nonhuman.glb","sha256":PIN},
            "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},"dependencies":[],
            "license":{"id":"MIT","redistribution":True},"provenance":{"author":"Fate Engine","source":"original generated technical fixture"}})
        material=src/"material.json"
        dump(material,{"version":1,"materials":{"GenericTechnical":{"semantic":"Generic"}}})
        motion=src/"motion.json"
        # Exact independent native JSON equivalent of existing GLB TailPivot clip.
        clip={"version":1,"duration_seconds":1,"tracks":[{"node":"TailPivot","rotation_xyzw":
            [[0,0,0,0,1],[.5,0,0,math.sqrt(.5),math.sqrt(.5)],[1,0,0,0,1]]}]}
        dump(motion,clip)
        doc={"version":1,"recipe":"recipe.json","brick_lockfile":"lock.json","asset_manifest":"navigation.asset.json",
             "character":{"asset_manifest":"actor.asset.json","position_meters":[2,0,0],"binding":"scene",
                 "material_profile":{"path":"material.json","sha256":sha(material)},
                 "motion":{"path":"motion.json","sha256":sha(motion)},"presentation_pose_hz":12}}
        project=src/"project.json";dump(project,doc)
        baseline=inventory(src)
        receipt=run(verifier,"inspect",project)
        assert receipt==run(verifier,"inspect",project)
        assert receipt["node_count"]==19 and receipt["joint_count"]==18 and receipt["track_node"]=="TailPivot"
        assert receipt["weighted_vertex_oracle_checks"]==270 and receipt["moved_vertex_samples"]>0
        assert receipt["unrelated_and_phase_zero_skin_exact"] is True
        if legacy_diagnostic:
            assert receipt["kind"]=="native.v1.nonhuman.legacy-compressed.diagnostic"
            assert receipt["sampler"]=="default-compressed" and receipt["default_explicit_compressed_pose_exact"] is True
            assert receipt["strict_precision_pass"] is False and receipt["skin_raw_failure_count"]>0
            assert 3e-4<receipt["skin_raw_max_component_m"]<=1e-3+1e-9
            assert 0<=receipt["raw_to_actual_ozz_neutral_max_component"]<=1e-3+1e-9
            assert receipt["first_skin_strict_failure"]["max_component_error_m"]>3e-4
        else:
            assert receipt["kind"]=="native.v1.nonhuman.standalone.clip.technical"
            assert 0<=receipt["raw_to_actual_ozz_neutral_max_component"]<=3e-4
        assert 0<=receipt["raw_to_actual_ozz_neutral_vertices_over_old_1e_5_threshold"]<=54
        assert receipt["motion_sha256"]==sha(motion) and receipt["material_sha256"]==sha(material) and receipt["glb_sha256"]==PIN
        assert receipt["scene_sha256"]==sha(src/"navigation_ring.glb") and receipt["recipe_sha256"]==sha(src/"recipe.json")
        assert receipt["native_gameplay_accepted"] is False and receipt["art_accepted"] is False
        negatives=[]
        for file,reason in ((asset,"Character GLB checksum mismatch"),(material,"Character material profile checksum mismatch"),
                            (motion,"Character motion checksum mismatch")):
            old=file.read_bytes();file.write_bytes(old+b" ")
            try:run(verifier,"inspect",project,want=reason)
            finally:file.write_bytes(old)
            negatives.append("native signed bytes "+file.name)
        bad=copy.deepcopy(clip);bad["tracks"][0]["node"]="MissingTail"
        original_motion=motion.read_bytes();original_project=project.read_bytes();dump(motion,bad)
        changed=copy.deepcopy(doc);changed["character"]["motion"]["sha256"]=sha(motion);dump(project,changed)
        try:run(verifier,"inspect",project,want="Character motion node must resolve uniquely")
        finally:motion.write_bytes(original_motion);project.write_bytes(original_project)
        negatives.append("rehashed missing arbitrary node")
        assert inventory(src)==baseline
        packaged=root/"package"
        metadata=stage.stage(src,project,verifier,kernel,packaged,verify=True,
            expected_project=sha(project),expected_recipe=sha(src/"recipe.json"))
        closure={item["path"]:item["sha256"] for item in metadata["files"]}
        packaged_project={"project/"+key for key in (
            "generated/nonhuman.glb","navigation.asset.json","navigation_ring.glb","recipe.json","lock.json",
            "actor.asset.json","material.json","motion.json","project.json")}
        assert {key for key in closure if key.startswith("project/")}==packaged_project
        for path in packaged_project:assert closure[path]==baseline[path.removeprefix("project/")]
        suffix=".exe" if os.name=="nt" else ""
        assert closure["bin/fate_world_kernel"+suffix]==original_kernel_sha
        assert closure["bin/fate_native_room"+suffix]==sha(verifier)
        assert inventory(src)==baseline
        hidden=root/"source-hidden";src.rename(hidden);relocated=root/"relocated";packaged.rename(relocated)
        assert not src.exists();binary=relocated/"bin"/("fate_native_room"+suffix)
        assert run(binary,"--check-bundle")==receipt
        assert run(binary,"--check-bundle")==receipt
        intact=inventory(relocated)
        bmotion=relocated/"project/motion.json";bmanifest=relocated/"bundle.json"
        braw=bmanifest.read_bytes();mraw=bmotion.read_bytes()
        # NativeBundle verifies actual file bytes, and the Project's own signed
        # motion ref still defeats a hash-consistent bundle receipt substitution.
        bmotion.write_bytes(mraw+b" ")
        try:
            run(binary,"--check-bundle",want="bundle checksum mismatch: project/motion.json")
            changed=copy.deepcopy(metadata)
            next(row for row in changed["files"] if row["path"]=="project/motion.json")["sha256"]=sha(bmotion)
            dump(bmanifest,changed)
            run(binary,"--check-bundle",want="Character motion checksum mismatch")
        finally:bmotion.write_bytes(mraw);bmanifest.write_bytes(braw)
        negatives.extend(["bundle actual byte tamper","rehashed bundle violates inner motion signature"])
        changed=copy.deepcopy(metadata);changed["files"]=[i for i in changed["files"] if i["path"]!="project/motion.json"]
        dump(bmanifest,changed)
        try:run(binary,"--check-bundle",want="project dependency is not listed in bundle.json: project/motion.json")
        finally:bmanifest.write_bytes(braw)
        negatives.append("bundle omitted actual consumed file")
        extra=relocated/"project/unconsumed.json";dump(extra,{})
        changed=copy.deepcopy(metadata);changed["files"].append({"path":"project/unconsumed.json","sha256":sha(extra)})
        dump(bmanifest,changed)
        try:run(binary,"--check-bundle",want="unused project dependency listed in bundle.json: project/unconsumed.json")
        finally:extra.unlink();bmanifest.write_bytes(braw)
        negatives.append("bundle unconsumed listed file")
        assert inventory(relocated)==intact and inventory(hidden)==baseline
        assert run(binary,"--check-bundle")==receipt and inventory(relocated)==intact
        print(json.dumps({"actual_receipt":receipt,"exact_package_file_count":len(closure),
            "exact_project_dependency_count":len(packaged_project),"cold_relocated_exact":True,
            "negative_cases":negatives,"source_tree_unchanged":True,"generated_glb_sha256":PIN,
            "kernel_packaged_hash_only":original_kernel_sha},sort_keys=True))
    assert sha(kernel)==original_kernel_sha
if __name__=="__main__":
    args=sys.argv[1:]
    assert len(args)==3 or (len(args)==4 and args[-1]=="--legacy-compressed-diagnostic")
    main(*(Path(arg).resolve() for arg in args[:3]),legacy_diagnostic=len(args)==4)
