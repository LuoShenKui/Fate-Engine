"""Real local composed scene descriptor with independent cooked visual candidate."""
import copy
import json
import os
import stat
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from native_saved_project_fork_test import stage, dump, sha, inventory
from native_character_revision_test import glb_variant
from native_editor_bind_character_test import renderable_rig, add_character


def create_fixture(source):
    base = Path(tempfile.mkdtemp(prefix="fate-env-review-")).resolve()
    # Existing stage enforces a fresh directory. Move it under the exact
    # generated temporary root prior to native review.
    staged = base / "staging"
    p = stage(staged, source)
    for member in staged.iterdir():
        member.rename(base / member.name)
    staged.rmdir()
    p = base / p.name
    (base / ".environment-review-fixture").write_bytes(b"Fate disposable environment review fixture v1\n")
    # Real distinct prepared peer, existing renderable GLB helper; keep the
    # original source scene actor and all existing signed Fidelity settings.
    actor = base / "actor/actor.glb"
    rig = renderable_rig(actor.read_bytes())
    actor.write_bytes(rig)
    am = base / "actor/actor.asset.json"
    m = json.loads(am.read_bytes());m["runtime"]["sha256"] = sha(actor);dump(am,m)
    peer = glb_variant(rig,lambda d:d.update(extras={"fate_fixture_role":"distinct-environment-revision-peer"}))
    peer_manifest = add_character(p,"environment-peer",peer,"environment-peer.glb")
    doc = json.loads(p.read_bytes())
    doc["additional_actors"]=[{"id":"peer","yaw_degrees":45,"character":{"asset_manifest":peer_manifest,"binding":"scene","position_meters":[2,0,.8]}}]
    dump(p,doc)
    trigger=base/"trigger";trigger.mkdir()
    shutil.copyfile(source/"systems/brick/packages/trigger_zone/manifest.json",trigger/"manifest.json")
    manifest = json.loads((trigger/"manifest.json").read_bytes())
    lock=base/"navigation.brick.lock.json";ld=json.loads(lock.read_bytes())
    ld["packages"].append({"package":manifest["id"],"version":manifest["version"],"source":{"type":"dir","uri":"file://trigger"},
        "checksum":"sha256:"+sha(trigger/"manifest.json"),"license":manifest["license"],
        "compat":{"engine":manifest["engine_compat"],"contract":manifest["contract_version"]}})
    dump(lock,ld)
    recipe=base/"navigation.recipe.json";r=json.loads(recipe.read_bytes())
    r["steps"][0]["instance_id"]="door_ui"
    r["steps"].append({"brick":"fate.trigger_zone.basic","instance_id":"zone_ui","position_meters":[5.25,.5,1.35],
                       "half_extents_meters":[.5,1,.45],"params":{"enabled":True}})
    r.setdefault("params",{})["event_links"]=[{"from":"zone_ui","to":"door_ui","event":event,"action":"Interact"} for event in ("OnEnter","OnLeave")]
    dump(recipe,r)
    raw=(base/"navigation_ring.glb").read_bytes()
    original=json.loads((base/"navigation.asset.json").read_bytes())
    def paint(j):
        j["materials"]=[{"pbrMetallicRoughness":{"baseColorFactor":[.18,.48,.72,1]}}]
        for mesh in j["meshes"]:
            for primitive in mesh["primitives"]:primitive["material"]=0
    changed=glb_variant(raw,paint)
    shift=glb_variant(changed,lambda j:j["nodes"][7]["translation"].__setitem__(2,j["nodes"][7]["translation"][2]+.25))
    for name,payload in (("candidate",changed),("collision",shift),("tamper",changed),("license",changed)):
        folder=base/name;folder.mkdir()
        glb=folder/"navigation_ring.glb";glb.write_bytes(payload)
        m=copy.deepcopy(original);m["asset"]["version"]="0.1.1"
        m["runtime"]["sha256"]=sha(glb)
        if name=="tamper":m["runtime"]["sha256"]="0"*64
        if name=="license":m["license"]["derivatives"]=False
        dump(folder/"navigation.asset.json",m)
    try:(base/"candidate-link.asset.json").symlink_to(base/"candidate/navigation.asset.json")
    except OSError:
        if sys.platform!="win32":raise
    return base,p,doc,recipe


def invoke_fixture(exe,root,*args,expected=0):
    project=root/"navigation.project.json";marker=root/".environment-review-inventory.json"
    rows=[];linked=False
    for file in sorted(root.rglob("*")):
        st=file.lstat()
        assert st.st_uid==os.getuid()
        if stat.S_ISLNK(st.st_mode):
            assert file==root/"candidate-link.asset.json" and file.readlink()==root/"candidate/navigation.asset.json"
            assert not linked;linked=True;continue
        assert file.resolve()==file
        if stat.S_ISDIR(st.st_mode):continue
        assert stat.S_ISREG(st.st_mode) and st.st_nlink==1 and 0<st.st_size<=8*1024*1024
        rows.append({"path":file.relative_to(root).as_posix(),"bytes":st.st_size,"sha256":sha(file)})
    assert 0<len(rows)<=256 and sum(row["bytes"] for row in rows)<=32*1024*1024
    with marker.open("x") as stream:
        json.dump({"schema":"fate.environment-review-fixture.v1","files":rows,"candidate_symlink":linked},stream,sort_keys=True)
    marker_pin=sha(marker)
    r=subprocess.run([str(exe),str(project),marker_pin,*args],capture_output=True,text=True,timeout=120)
    print(r.stdout+r.stderr,end="");assert r.returncode==expected,(r.returncode,args)
    # Retire only the exact private marker we exclusively created after
    # the actual child exited; retain everything on unexpected failure.
    assert marker.resolve()==marker and marker.stat().st_nlink==1 and sha(marker)==marker_pin
    marker.unlink()
    return r.stdout+r.stderr


def main(exe, source, ui=False):
    base,p,doc,recipe=create_fixture(source)
    def run(*args,root=base,expected=0):
        return invoke_fixture(exe,root,*args,expected=expected)
    if ui:
        before=inventory(base)
        native=run()
        assert "Actual environment revision SDL/Vulkan" in native
        expected=copy.deepcopy(doc);expected["asset_manifest"]="candidate/navigation.asset.json"
        assert json.loads(p.read_bytes())==expected
        after=inventory(base)
        assert before.keys()==after.keys() and {k for k in before if before[k]!=after[k]}=={p.name}
        print(f"Retained exact SDL environment revision fixture: {base}")
        return
    # A correctly repinned malicious descriptor must fail independently of
    # inventory integrity, before ordinary native Open or any publication.
    repointed=Path(tempfile.mkdtemp(prefix="fate-env-review-")).resolve()
    shutil.copytree(base,repointed,dirs_exist_ok=True,symlinks=True)
    copied_link=repointed/"candidate-link.asset.json"
    if copied_link.is_symlink():
        assert copied_link.readlink()==base/"candidate/navigation.asset.json"
        copied_link.unlink();copied_link.symlink_to(repointed/"candidate/navigation.asset.json")
    wrong=repointed/p.name;bad=json.loads(wrong.read_bytes())
    bad["recipe"]=str(recipe);dump(wrong,bad)
    bad_before=inventory(repointed);source_before=inventory(base)
    refused=run(root=repointed,expected=1)
    assert "Generated Project must name exact local Recipe" in refused
    assert inventory(repointed)==bad_before and inventory(base)==source_before
    print(f"Retained exact repointed rejection fixture: {repointed}")
    before=inventory(base)
    pin=run("review").strip().splitlines()[-1].split(",")
    assert pin[0]=="EnvironmentReviewed" and len(pin)==3 and inventory(base)==before
    # Actual first reviewed manifest token from native, then only this
    # Python-owned fresh fixture is changed. Native never mutates asset bytes.
    m=base/"candidate/navigation.asset.json";original_bytes=m.read_bytes();m.write_bytes(original_bytes+b" ")
    stale_before=inventory(base)
    assert "EnvironmentStaleRefused" in run("stale",pin[1],pin[2])
    assert inventory(base)==stale_before
    m.write_bytes(original_bytes)
    before=inventory(base);out=run()
    assert "EnvironmentVisualRevision," in out
    expected=copy.deepcopy(doc);expected["asset_manifest"]="candidate/navigation.asset.json"
    assert json.loads(p.read_bytes())==expected
    after=inventory(base)
    assert before.keys()==after.keys() and {k for k in before if before[k]!=after[k]}=={p.name}
    print("Exact local assets, Recipe, Brick, actor and Fidelity closure retained; only environment descriptor link changed.")
    # Retain all exact generated evidence, especially any abnormal fixture.
    print(f"Retained disposable environment review fixture: {base}")
if __name__=="__main__":
    assert len(sys.argv)==3 or (len(sys.argv)==4 and sys.argv[3]=="--ui")
    main(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve(),ui=len(sys.argv)==4)
