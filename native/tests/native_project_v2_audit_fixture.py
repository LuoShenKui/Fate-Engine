#!/usr/bin/env python3
"""Real pinned existing Shino/Navigation Ring technical compatibility fixture.
No production character, no model upload, no play/session/authoring admission.
Build a fresh disposable project-local clone and apply actual byte negatives.
"""
import copy
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

PIN = "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"
def sha(p):
    with p.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()
def dump(path, doc):
    path.write_text(json.dumps(doc, indent=2, sort_keys=True)+"\n", encoding="utf-8")
def load(path):
    return json.loads(path.read_text(encoding="utf-8"))
def inventory(root):
    return {str(p.relative_to(root)):sha(p) for p in root.rglob("*") if p.is_file()}
def run(exe, mode, project, expected, want=None):
    before=inventory(project.parent)
    r=subprocess.run([str(exe),mode,str(project),expected],capture_output=True,text=True,timeout=90)
    assert inventory(project.parent)==before,"audit unexpectedly wrote Project files"
    if want is None:
        assert r.returncode==0,(mode,r.stdout,r.stderr)
        return None if mode=="legacy" else json.loads(r.stdout)
    assert r.returncode==1 and want in r.stderr,(want,r.returncode,r.stdout,r.stderr)

def main(exe, repo, shino):
    assert sha(shino)==PIN,"expected exact authorized Shino technical source"
    fixtures=repo/"native"/"fixtures"
    with tempfile.TemporaryDirectory(prefix="fate-v2-audit-") as d:
        root=Path(d).resolve()
        for name in ("navigation.asset.json","navigation_ring.glb","navigation.recipe.json","navigation.brick.lock.json",
                     "shino_face_field_diagnostic.png"):
            shutil.copyfile(fixtures/name,root/name)
        (root/"door").mkdir()
        shutil.copyfile(repo/"systems/brick/packages/door/manifest.json",root/"door/manifest.json")
        lock=load(root/"navigation.brick.lock.json");lock["packages"][0]["source"]["uri"]="file://door"
        dump(root/"navigation.brick.lock.json",lock)
        shutil.copyfile(repo/"style/profiles/anime/programmable-cel-v1.json",root/"ramp.json")
        shutil.copyfile(shino,root/"actor.vrm")
        deps=set(inventory(root))
        def signed(name,doc):
            p=root/name;dump(p,doc);deps.add(name);return {"path":name,"sha256":sha(p)}
        def character(id,position,goal=None):
            manifest=signed(id+".asset.json",{
                "asset":{"id":"fate.asset.shino-technical."+id,"type":"CharacterAsset"},
                "runtime":{"format":"glb","entry":"actor.vrm","sha256":PIN},
                "license":{"id":"CC0-1.0"},"compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},"dependencies":[]})
            source=load(fixtures/"shino_material_profile.json")
            source["materials"]["F00_000_00_Face_00_SKIN"]["face_field"]={
                "png":"shino_face_field_diagnostic.png","sha256":sha(root/"shino_face_field_diagnostic.png"),"head":"J_Bip_C_Head",
                "softness":.05,"seam":.035,"shadow":.20,"light":.83}
            mat=signed(id+".material.json",source)
            # Explicit neutral identity (empty authored shapes supported by existing loader).
            ident=signed(id+".identity.json",{"version":1,"asset_sha256":PIN,"shapes":[]})
            motion={role:signed(id+"."+role+".json",load(fixtures/"shino_arm_motion_receipt.json"))
                    for role in ("idle","move","air")}
            c={"asset_manifest":manifest["path"],"asset_manifest_sha256":manifest["sha256"],
                "material_profile":mat,"identity_profile":ident,"position_meters":position,
                "binding":"player" if goal is None else "scene","presentation_pose_hz":24,
                "locomotion":{"move_speed_mps":1.8,"blend_seconds":.15,"walk_cycle_meters":1.4,**motion,
                "walk_support":{side:{"nodes":[f"J_Bip_{letter}_{n}" for n in ("UpperLeg","LowerLeg","Foot")],
                    "phase":phase,"max_correction_m":.06,"max_planted_slip_mps":.06,"max_support_edge_slip_mps":.24}
                    for side,letter,phase in (("left","L",[.02,.48,.02]),("right","R",[.52,.98,.02]))}}}
            if goal is not None:c["route_goal_meters"]=goal
            return c
        primary=character("primary",[5.25,.05,.45])
        peers=[{"id":who,"yaw_degrees":90,"support_sole_material":"F00_001_01_Shoes_01_CLOTH",
                "character":character(who,start,goal)} for who,start,goal in (
                    ("npc-a",[1.5,0,.9],[6.5,0,.9]),("npc-b",[1.5,0,-.9],[6.0,0,-.9]))]
        base={"version":1,"recipe":"navigation.recipe.json","brick_lockfile":"navigation.brick.lock.json",
              "asset_manifest":"navigation.asset.json","anime_ramp_profile":"ramp.json"}
        # Actual legacy v1 Project loaded before and after all v2 negatives.
        legacy=root/"legacy.project.json";dump(legacy,base)
        run(exe,"legacy",legacy,"-")
        doc={**base,"version":2,"profile":"humanoid-routed","character":primary,"additional_actors":peers,
             "dependency_sha256":{name:sha(root/name) for name in sorted(deps)}}
        project=root/"candidate.project.json";dump(project,doc);reviewed=sha(project)
        receipt=run(exe,"audit",project,reviewed)
        run(exe,"physical-owner",project,reviewed,"Verified physical scene owner requires humanoid-routed-physical profile")
        assert receipt["production_admitted"] is False and receipt["project_sha256"]==reviewed
        assert receipt["profile"]=="humanoid-routed" and receipt["dependency_sha256"]==doc["dependency_sha256"]
        assert set(receipt["actors"])=={"primary","npc-a","npc-b"}
        for id,c in (("primary",primary),*((a["id"],a["character"]) for a in peers)):
            assert receipt["actors"][id]=={
                "manifest_sha256":c["asset_manifest_sha256"],"glb_sha256":PIN,
                "material_sha256":c["material_profile"]["sha256"],"identity_sha256":c["identity_profile"]["sha256"],
                "motion_sha256_by_role":{r:c["locomotion"][r]["sha256"] for r in ("idle","move","air")}}
        negatives=[]
        def invalid(case,change,want):
            change_doc=copy.deepcopy(doc);change(change_doc);dump(project,change_doc)
            run(exe,"audit",project,sha(project),want);negatives.append(case);dump(project,doc)
        def changed_bytes(name):
            p=root/name
            with p.open("ab") as f:f.write(b" ")
            try:run(exe,"audit",project,reviewed,"V2 dependency digest mismatch")
            finally:
                with p.open("r+b") as f:f.truncate(p.stat().st_size-1)
            assert sha(p)==doc["dependency_sha256"][name]
            negatives.append("tampered "+name)
        # Actor manifests have their own direct bound checksum gate (reviewed
        # bytes passed to shared decoder); test independently of outer closure.
        for who in ("primary","npc-a","npc-b"):
            c=primary if who=="primary" else next(a["character"] for a in peers if a["id"]==who)
            # Mutate each exact reviewed link under a fresh outer digest; file
            # bytes untouched. Shared decoder must reject role mismatch.
            def target(x):
                return x["character"] if who=="primary" else next(a["character"] for a in x["additional_actors"] if a["id"]==who)
            invalid("manifest "+who,lambda x:target(x).update(asset_manifest_sha256="0"*64),"V2 Character manifest checksum mismatch")
            invalid("material "+who,lambda x:target(x)["material_profile"].update(sha256="0"*64),"Character material profile checksum mismatch")
            invalid("identity "+who,lambda x:target(x)["identity_profile"].update(sha256="0"*64),"Character identity profile checksum mismatch")
            for role in ("idle","move","air"):
                invalid(role+" "+who,lambda x:target(x)["locomotion"][role].update(sha256="0"*64),"Character motion checksum mismatch")
        # Independently tamper the actual selected actor bytes, not just links.
        for name,want in (
            ("npc-b.asset.json","V2 Character manifest checksum mismatch"),
            ("npc-b.material.json","Character material profile checksum mismatch"),
            ("npc-b.identity.json","Character identity profile checksum mismatch"),
            ("npc-b.move.json","Character motion checksum mismatch"),
            ("shino_face_field_diagnostic.png","checksum mismatch")):
            p=root/name;old=p.read_bytes();p.write_bytes(old+b" ")
            try:run(exe,"audit",project,reviewed,want)
            finally:p.write_bytes(old)
            negatives.append("tampered bytes "+name)
        # Actual hash-consistent manifest metadata change, with a revised declared
        # closure and direct actor link, is still a different outer Project.
        m=root/"npc-b.asset.json";old=m.read_bytes();new=load(m);new["asset"]["id"]="different.revision";dump(m,new)
        changed=copy.deepcopy(doc);changed["additional_actors"][1]["character"]["asset_manifest_sha256"]=sha(m)
        changed["dependency_sha256"]["npc-b.asset.json"]=sha(m);dump(project,changed)
        try:run(exe,"audit",project,reviewed,"reviewed Project digest mismatch")
        finally:m.write_bytes(old);dump(project,doc)
        negatives.append("hash-consistent unreviewed manifest revision")
        # Actual hash-consistent local replacement cannot slip through pinned descriptor.
        # Test shared GLB checksum through native signed role (before closure callback).
        asset=root/"actor.vrm"
        with asset.open("ab") as f:f.write(b" ")
        try:run(exe,"audit",project,reviewed,"Character GLB checksum mismatch")
        finally:
            with asset.open("r+b") as f:f.truncate(asset.stat().st_size-1)
        assert sha(asset)==PIN;negatives.append("tampered shared GLB")
        for name in ("navigation.recipe.json","navigation.brick.lock.json","navigation.asset.json","ramp.json"):
            changed_bytes(name)
        # Brick has its own verified lock digest; existing byte guard must refuse.
        brick=root/"door/manifest.json";old=brick.read_bytes();brick.write_bytes(old+b" ")
        try:run(exe,"audit",project,reviewed,"Brick manifest checksum mismatch")
        finally:brick.write_bytes(old)
        negatives.append("tampered Brick")
        invalid("duplicate ID",lambda x:x["additional_actors"][1].update(id="npc-a"),"duplicate actor ID")
        invalid("reserved ID",lambda x:x["additional_actors"][1].update(id="primary"),"duplicate actor ID")
        invalid("one peer",lambda x:x["additional_actors"].pop(),"exactly two routed peers")
        invalid("three peers",lambda x:x["additional_actors"].append(copy.deepcopy(x["additional_actors"][0])),"exactly two routed peers")
        invalid("second player",lambda x:x["additional_actors"][1]["character"].update(binding="player"),"route/player role mismatch")
        invalid("primary routes",lambda x:x["character"].update(route_goal_meters=[2,0,2]),"route/player role mismatch")
        invalid("unknown actor capability",lambda x:x["additional_actors"][0]["character"].update(secondary_spring_roots=["dummy"]),"unsupported member")
        invalid("unknown locomotion capability",lambda x:x["character"]["locomotion"].update(unknown=True),"unsupported member")
        invalid("unknown profile",lambda x:x.update(profile="arbitrary-creature"),"Unsupported Project v2 profile")
        # Digest comparison consumes only strings already explicitly required
        # by V2Actor/V2Link; never coerce numbers, arrays or booleans.
        invalid("manifest digest nonstring",lambda x:x["character"].update(asset_manifest_sha256=7),"invalid actor manifest reference")
        invalid("material digest nonstring",lambda x:x["character"]["material_profile"].update(sha256=7),"invalid signed file reference")
        invalid("identity digest nonstring",lambda x:x["additional_actors"][1]["character"]["identity_profile"].update(sha256=[]),"invalid signed file reference")
        invalid("motion digest nonstring",lambda x:x["additional_actors"][0]["character"]["locomotion"]["move"].update(sha256=True),"invalid signed file reference")
        invalid("wrong signed sole",lambda x:x["additional_actors"][1].update(support_sole_material="not-a-signed-slot"),"cannot identify distinct signed heel/toe")
        invalid("missing closure",lambda x:x["dependency_sha256"].pop("npc-b.move.json"),"undeclared dependency")
        extra=root/"unused.json";dump(extra,{"unused":True})
        invalid("extra closure",lambda x:x["dependency_sha256"].update({"unused.json":sha(extra)}),"unconsumed dependencies")
        extra.unlink()
        invalid("escape closure",lambda x:x["dependency_sha256"].update({"../outside.json":"0"*64}),"invalid closure member")
        # Actual symlink within Project still forbidden, no escaped read.
        src=root/"npc-b.move.json";saved=src.read_bytes();src.unlink();src.symlink_to(root/"npc-a.move.json")
        try:run(exe,"audit",project,reviewed,"not regular Project-local file")
        finally:src.unlink();src.write_bytes(saved)
        negatives.append("symlink")
        original=project.read_bytes();project.write_bytes(original.replace(b'"version": 2',b'"version": 2, "version": 2'))
        run(exe,"audit",project,sha(project),"duplicate JSON member");project.write_bytes(original);negatives.append("duplicate raw Project key")
        revised=copy.deepcopy(doc);revised["additional_actors"][0]["yaw_degrees"]=80;dump(project,revised)
        run(exe,"audit",project,reviewed,"reviewed Project digest mismatch");dump(project,doc);negatives.append("unreviewed Project change")
        # Absence is represented honestly (no fabricated neutral morph).
        without=copy.deepcopy(doc);without["additional_actors"][1]["character"].pop("identity_profile")
        without["dependency_sha256"].pop("npc-b.identity.json");dump(project,without)
        absent=run(exe,"audit",project,sha(project))
        assert absent["actors"]["npc-b"]["identity_sha256"] is None
        dump(project,doc)
        assert sha(project)==reviewed
        assert run(exe,"audit",project,reviewed)==receipt
        run(exe,"legacy",legacy,"-")
        print(json.dumps({"test":"actual pinned three-actor read-only v2 audit","negative_cases":negatives,
                          "receipt":receipt,"legacy_before_after":True,"unchanged_source":True},sort_keys=True))
    assert sha(shino)==PIN
if __name__=="__main__":
    main(*(Path(x).resolve() for x in sys.argv[1:]))
