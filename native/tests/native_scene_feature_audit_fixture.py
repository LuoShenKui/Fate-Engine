"""Actual DCC feature source custody/CPU audit only, no Play or package publish."""
import copy, importlib.util, json, shutil, struct, subprocess, sys, tempfile
from pathlib import Path
from native_generic_feature_composition_fixture import project, GROUPS
from native_project_v2_control_bake_fixture import verify_source, GLB_SHA, CLIPS
from native_project_v2_precision_fixture import sha, dump, inventory

def main(repo,exe):
    asset,_,_,sources=verify_source(repo)
    spec=importlib.util.spec_from_file_location("native_stage",repo/"native/stage_native_project.py")
    stage=importlib.util.module_from_spec(spec);spec.loader.exec_module(stage)
    root=Path(tempfile.mkdtemp(prefix="fate-scene-feature-audit-")).resolve()
    print("Retained exact source audit:",root,flush=True)
    inputs=root/"inputs";evidence=root/"evidence";inputs.mkdir(mode=0o700);evidence.mkdir(mode=0o700)
    p,_=project(repo,inputs/"room",asset,sources[GROUPS[0]][0])
    room=p.parent;doc=json.loads(p.read_bytes());peer=copy.deepcopy(doc["character"])
    for k in ("presentation_pose_hz","motion","rig_semantics"):peer.pop(k)
    for group in GROUPS:shutil.copyfile(sources[group][0],room/(group+".json"))
    rows=[{"group":g,"motion":{"path":g+".json","sha256":CLIPS[g][0]},"rate":r,"initial_seconds":t}
          for g,r,t in zip(GROUPS,[.5,1.,2.],[.25,.5,.75],strict=True)]
    peer["scene_feature_motion"]={"version":1,"rig_semantics":doc["character"]["rig_semantics"],"features":list(reversed(rows))}
    peer["position_meters"]=[2,0,0]
    primary=copy.deepcopy(doc["character"])
    for k in ("asset_manifest_sha256","presentation_pose_hz","motion","rig_semantics"):primary.pop(k)
    primary["position_meters"]=[0,0,0]
    base={"version":1,"recipe":doc["recipe"],"brick_lockfile":doc["brick_lockfile"],"asset_manifest":doc["asset_manifest"],
          "character":primary,"additional_actors":[{"id":"display-actor","character":peer}]}
    def create(name,change=None):
        d=copy.deepcopy(base)
        if change:change(d,d["additional_actors"][0]["character"]["scene_feature_motion"])
        f=room/(name+".json");dump(f,d);return f
    positives=[create("positive"+str(n),lambda d,s,n=n:s.update(features=rows[:n])) for n in (1,2,3)]
    negatives=[
        (create("route",lambda d,s:d["additional_actors"][0]["character"].update(route_goal_meters=[4,0,0])),"exact object shape"),
        (create("sole",lambda d,s:d["additional_actors"][0].update(support_sole_material="shoe")),"physical support conflict"),
        (create("primary",lambda d,s:d["character"].update(scene_feature_motion=s)),"exactly one"),
        (create("wrong-binding",lambda d,s:d["additional_actors"][0]["character"].update(binding="player")),"stationary scene binding"),
        (create("unknown-group",lambda d,s:s["features"][0].update(group="unknown")),"exact reviewed semantic group"),
        (create("duplicate-group",lambda d,s:s["features"][1].update(group=s["features"][0]["group"])),"distinct groups"),
        (create("wrong-track-owner",lambda d,s:s["features"][0].update(group="grasp-b")),"escapes"),
        (create("bad-rate",lambda d,s:s["features"][0].update(rate=5)),"clock outside"),
        (create("bad-start",lambda d,s:s["features"][0].update(initial_seconds=2)),"clock outside"),
        (create("stale-motion",lambda d,s:s["features"][0]["motion"].update(sha256="0"*64)),"checksum mismatch"),
        (create("foreign-path",lambda d,s:s["features"][0]["motion"].update(path="../wing-a.json")),"exact file reference"),
    ]
    # Exact disposable copy with a deliberately nonzero default target;
    # repin every affected source link so custody is not the rejection.
    stock=(room/"character.glb").read_bytes()
    n,kind=struct.unpack_from("<I4s",stock,12);assert kind==b"JSON"
    data=json.loads(stock[20:20+n]);assert data["meshes"][0]["weights"]==[0.]
    data["meshes"][0]["weights"]=[.25]
    j=json.dumps(data,separators=(",",":"),ensure_ascii=False).encode();j+=b" "*((-len(j))%4)
    modified=struct.pack("<4sII",b"glTF",2,20+len(j)+len(stock[20+n:]))+struct.pack("<I4s",len(j),b"JSON")+j+stock[20+n:]
    active=room/"active-morph.glb";active.write_bytes(modified)
    manifest=json.loads((room/"actor.asset.json").read_bytes());manifest["runtime"].update(entry=active.name,sha256=sha(active))
    am=room/"active-morph.asset.json";dump(am,manifest)
    wrapper=json.loads((room/"semantics/rig-semantics.json").read_bytes());wrapper["asset_sha256"]=sha(active)
    aw=room/"semantics/active-morph-semantics.json";dump(aw,wrapper)
    def active_morph(d,s):
        d["additional_actors"][0]["character"].update(asset_manifest=am.name,asset_manifest_sha256=sha(am))
        s["rig_semantics"]={"path":"semantics/"+aw.name,"sha256":sha(aw)}
    negatives.append((create("active-morph",active_morph),"neutral position-only morph"))
    # Real ordinary dependency escape attempted against only an owned test
    # sentinel. Never read any arbitrary external source. Exact descriptor
    # digest is repinned; expected inventory excludes this sibling.
    outside=inputs/"outside-recipe.json";dump(outside,{"version":1,"id":"outside-owned-test-fixture","steps":[]})
    negatives.extend([
        (create("ordinary-absolute",lambda d,s:d.update(recipe=str(outside))),"expected a relative path"),
        (create("ordinary-escape",lambda d,s:d.update(recipe="../outside-recipe.json")),"outside pinned Project-local closure"),
    ])
    # Valid locked Door source and two dependency-boundary negatives.
    # These are not audio playback tests: the WAV is deliberately absent.
    # Exact error member identifies which lexical reference was refused.
    door=room/"door";door.mkdir()
    dm=door/"manifest.json";shutil.copyfile(repo/"systems/brick/packages/door/manifest.json",dm)
    md=json.loads(dm.read_bytes())
    lock=room/"door-lock.json";dump(lock,{"version":1,"packages":[{"package":md["id"],"version":md["version"],
        "source":{"type":"dir","uri":"file://door"},"checksum":"sha256:"+sha(dm),"license":md["license"],
        "compat":{"engine":md["engine_compat"],"contract":md["contract_version"]}}]})
    amf=room/"door-audio-test.asset.json"
    dump(amf,{"asset":{"id":"fate.fixture.source-audit-door","type":"AudioAsset"},
        "runtime":{"format":"wav","entry":"door-audio-test.wav","sha256":"0"*64},
        "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},
        "license":{"id":"MIT","redistribution":True},"dependencies":[]})
    dr=room/"door-recipe.json"
    dump(dr,{"version":1,"id":"scene-feature-source-audit-door","steps":[{"brick":"door","instance_id":"audit-door",
        "position_meters":[4,0,0],"params":{"locked":False},
        "slot_bindings":{"audio.open_close":{"version":1,"asset_manifest":amf.name,"sha256":sha(amf)}}}]})
    def door_source(d,s):d.update(recipe=dr.name,brick_lockfile=lock.name)
    negatives.extend([
        (create("door-unpinned-manifest",door_source),"outside pinned Project-local closure: "+amf.name),
        (create("door-unpinned-wav",door_source),"outside pinned Project-local closure: door-audio-test.wav"),
    ])
    before=inventory(inputs);dump(evidence/"before.json",before)
    ordinary_names=["recipe.json","lock.json","navigation.asset.json","navigation_ring.glb"]
    feature_names=["actor.asset.json","character.glb","material.json","semantics/rig-semantics.json","semantics/rig-plan.json"]
    def full_pins(n=3,active=False):
        names=[*ordinary_names,*feature_names,*[g+".json" for g in GROUPS[:n]]]
        if active:names.extend(["active-morph.glb","active-morph.asset.json","semantics/active-morph-semantics.json"])
        return {name:sha(room/name) for name in names}
    def actual(f,expected,pins,label=None):
        label=label or f.stem
        args=[str(exe),str(f),sha(f),expected,*[v for row in sorted(pins.items()) for v in row]]
        out=err=b"";status=None
        try:
            r=subprocess.run(args,capture_output=True,timeout=60)
            out,err,status=r.stdout,r.stderr,r.returncode
        except subprocess.TimeoutExpired as e:out,err,status=e.stdout or b"",e.stderr or b"","timeout"
        finally:
            (evidence/(label+".stdout")).write_bytes(out);(evidence/(label+".stderr")).write_bytes(err)
            dump(evidence/(label+".status.json"),{"status":status})
            assert inventory(inputs)==before
        assert status==0 and not err,(status,out,err)
        return json.loads(out)
    try:
        for n,f in enumerate(positives,1):
            pins=full_pins(n);receipt=actual(f,"pass",pins)
            assert receipt["project_sha256"]==sha(f) and receipt["actor_id"]=="display-actor" and receipt["runtime_ready"] is False and receipt["product_ready"] is True and receipt["publication_retained"] is True
            expected={name:sha(room/name) for name in ["actor.asset.json","character.glb","material.json","semantics/rig-semantics.json","semantics/rig-plan.json",*[g+".json" for g in GROUPS[:n]]]}
            assert receipt["dependency_sha256"]==stage.collect_scene_feature_dependencies(f,sha(f))==expected
            assert receipt["project_dependency_sha256"]==pins
            assert receipt["features"]==[{**{k:v for k,v in row.items() if k!="motion"},"motion_sha256":row["motion"]["sha256"],"duration_seconds":1.} for row in rows[:n]]
        for f,expected in negatives:
            pins=full_pins(active=f.stem=="active-morph")
            if f.stem.startswith("door-unpinned-"):
                del pins["recipe.json"];del pins["lock.json"]
                pins.update({dr.name:sha(dr),lock.name:sha(lock),"door/manifest.json":sha(dm)})
                if f.stem=="door-unpinned-wav":pins[amf.name]=sha(amf)
            assert actual(f,expected,pins)["audit_refused"]
        # Exact complete consumed set, not merely a subset. A real additional
        # pinned but unused local source must refuse after all actual reads.
        extra=full_pins(3);extra["active-morph.glb"]=sha(active)
        assert actual(positives[-1],"audit-only:unconsumed Project closure dependency",extra,"unconsumed-pin")["audit_refused"]
        omitted=full_pins(3);del omitted["recipe.json"]
        assert actual(positives[-1],"audit-only:outside pinned Project-local closure",omitted,"omitted-pin")["audit_refused"]
        for n,f in enumerate(positives,1):
            collector=stage.Closure(room)
            assert collector.collect(f)==f.relative_to(room)
            assert {k.as_posix():v for k,v in collector.inputs.items()}=={f.name:sha(f),**full_pins(n)}
            no_verify=evidence/("unverified-stage-"+str(n))
            try:stage.stage(room,f,exe,exe,no_verify,verify=False)
            except ValueError as e:assert str(e)=="Scene feature staging requires actual relocated native verification" and not no_verify.exists()
            else:raise AssertionError("feature staging bypassed relocated validation")
        bad=next(f for f,_ in negatives if f.stem=="stale-motion")
        try:stage.collect_scene_feature_dependencies(bad,sha(bad))
        except ValueError as e:assert "checksum mismatch" in str(e)
        else:raise AssertionError("staging closure accepted stale motion")
    finally:
        dump(evidence/"after.json",inventory(inputs));assert inventory(inputs)==before
        verify_source(repo)
    print("Actual scene feature source-only audit: 3 positive, 18 rejected, ordinary product binding+clock verified; unverified staging refused; diagnostic remains value-only")
if __name__=="__main__":main(Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve())
