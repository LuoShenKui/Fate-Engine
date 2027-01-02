"""Actual composed Editor Play/active Stop/direct/source-hidden bundle, with
one stationary display-only authored DCC actor and unchanged old player.
Fixture source preparation is not an editor authoring UI claim."""
import copy,hashlib,json,math,os,shutil,struct,sys,tempfile
from pathlib import Path
from native_composed_editor_game_test import actions,sha,staged,tree
from native_composed_editor_operator_fixture import run_capture,run_active_stop,pin_inventory,localize_bound_scene
from native_project_v2_control_bake_fixture import verify_source,GLB_SHA,CLIPS,NEUTRAL_PLAN
from native_generic_feature_composition_fixture import GROUPS,rotation
from native_project_v2_dcc_precision_fixture import EPS,flat,diff

def dump(p,d):p.write_text(json.dumps(d,sort_keys=True,allow_nan=False)+"\n")
def f32(x):return struct.unpack("<f",struct.pack("<f",x))[0]
def prepare_feature(project,asset,sources):
    folder=project.parent/"features";folder.mkdir()
    shutil.copyfile(asset,folder/"actual-technical-neutral.glb")
    shutil.copyfile(asset.with_name("plan.json"),folder/"rig-plan.json")
    assert sha(folder/"actual-technical-neutral.glb")==GLB_SHA and sha(folder/"rig-plan.json")==NEUTRAL_PLAN
    manifest=folder/"actor.asset.json"
    dump(manifest,{"asset":{"id":"fate.technical.scene-display-feature","type":"CharacterAsset","version":"0.1.0"},
        "runtime":{"format":"glb","entry":"actual-technical-neutral.glb","sha256":GLB_SHA},
        "compatibility":{"engine":">=0.1.0","fate_asset_protocol":">=0.1 <0.2"},"dependencies":[],
        "license":{"id":"MIT","redistribution":True},"provenance":{"author":"Fate Engine","source":"actual original Blender technical deform rig"}})
    material=folder/"generic.json";dump(material,{"version":1,"materials":{"GenericTechnical":{"semantic":"Generic"}}})
    wrapper=folder/"rig-semantics.json";dump(wrapper,{"version":1,"asset_sha256":GLB_SHA,
        "plan":{"path":"rig-plan.json","sha256":NEUTRAL_PLAN}})
    rows=[]
    for g,r,t in zip(GROUPS,(.5,1.,2.),(.25,.5,.75),strict=True):
        motion=folder/(g+".json");shutil.copyfile(sources[g][0],motion);assert sha(motion)==CLIPS[g][0]
        rows.append({"group":g,"rate":r,"initial_seconds":t,"motion":{"path":"features/"+motion.name,"sha256":sha(motion)}})
    doc=json.loads(project.read_bytes());peer=doc["additional_actors"][0]
    assert peer["id"]=="composition_npc" and peer["yaw_degrees"]==45
    peer["character"]={"asset_manifest":"features/"+manifest.name,"asset_manifest_sha256":sha(manifest),
        "binding":"scene","position_meters":[2.,1.65,.8],"material_profile":{"path":"features/"+material.name,"sha256":sha(material)},
        "scene_feature_motion":{"version":1,"rig_semantics":{"path":"features/"+wrapper.name,"sha256":sha(wrapper)},"features":list(reversed(rows))}}
    dump(project,doc)
    return rows,{p.relative_to(project.parent).as_posix():sha(p) for p in folder.iterdir()}

def verify_trace(log,rig,sources,rows,pin,count):
    records=[json.loads(x.split(",",1)[1]) for x in log.splitlines() if x.startswith("AdditionalSceneFeatureFrame,")]
    assert len(records)==count,len(records)
    phases=[r["initial_seconds"] for r in rows]
    first=None;max_matrix=max_skin=0.
    nodes={g:rig.related(sources[g][4])[0] for g in GROUPS};verts={g:rig.related(sources[g][4])[1] for g in GROUPS}
    protected=set(range(20))-set.union(*nodes.values());pverts=set(range(54))-set.union(*verts.values())
    assert protected and pverts
    positive={g:False for g in GROUPS};mixed=set(i for i,w in enumerate(rig.weights) if sum(x>0 for x in w)>1);mixed_positive=set()
    for i,q in enumerate(records):
        assert q["actor"]=="composition_npc" and q["binding_sha256"]==pin and q["publication"]==i+1
        delta=q["delta"];assert abs(delta-f32(1/60))<1e-8
        merged={"tracks":[]}
        for j,(row,clock) in enumerate(zip(rows,q["clocks"],strict=True)):
            g=row["group"];assert clock["group"]==g and clock["rate"]==row["rate"]
            sample=f32(phases[j])%1.
            assert abs(clock["seconds"]-sample)<1e-7
            phases[j]=(phases[j]+row["rate"]*delta)%1.
            assert abs(clock["next_seconds"]-phases[j])<1e-7
            clip=sources[g][1]
            for track in clip["tracks"]:
                merged["tracks"].append({"node":track["node"],"rotation_xyzw":[[0.,*rotation(track["rotation_xyzw"],sample)]]})
        fk=rig.world(merged,0.);lbs=rig.skin(fk)
        assert len(q["pose"])==20 and len(q["skin"])==54
        for actual,expected in zip(q["pose"],fk,strict=True):max_matrix=max(max_matrix,diff(actual,flat(expected)))
        for actual,expected in zip(q["skin"],lbs,strict=True):max_skin=max(max_skin,diff(actual,expected))
        assert max(max_matrix,max_skin)<=EPS
        if first is None:first=q
        for n in protected:assert q["pose"][n]==first["pose"][n]
        for n in pverts:assert q["skin"][n]==first["skin"][n]
        for g in GROUPS:
            positive[g]|=any(diff(q["pose"][n],first["pose"][n])>1e-5 for n in nodes[g]) and any(diff(q["skin"][n],first["skin"][n])>1e-5 for n in verts[g])
        mixed_positive.update(n for n in mixed if diff(q["skin"][n],first["skin"][n])>1e-5)
    assert all(positive.values()) and mixed_positive
    return records,{"frames":count,"matrix_checks":count*20,"skin_checks":count*54,"matrix_max":max_matrix,"skin_max_m":max_skin,
        "protected_nodes":len(protected),"protected_vertices":len(pverts),"positive_groups":sorted(positive),"positive_mixed_vertices":len(mixed_positive)}

def raster(log,pin):
    rows=[x.split(",") for x in log.splitlines() if x.startswith("AdditionalSceneFeatureRaster,")]
    assert len(rows)==1 and len(rows[0])==7
    _,binding,changed,alpha,final,initial,replay=rows[0]
    assert binding==pin and int(changed)>=16 and int(alpha)==0 and final==replay and final!=initial
    assert all(len(x)==64 and all(c in "0123456789abcdef" for c in x) for x in (final,initial))
    return {"changed":int(changed),"alpha_mismatch":int(alpha),"final":final,"initial":initial,"replay":replay}

def run(driver,room,player,repo,base):
    asset,rig,mapping,sources=verify_source(repo)
    (base/".operator-fixture").write_bytes(b"FATE_COMPOSED_EDITOR_OPERATOR_DISPOSABLE_V1\n")
    root=base/"source";root.mkdir(mode=0o700)
    project,assets=staged(root,repo,[])
    # Localize the existing exact world dependencies before real old API seed;
    # the Trigger transaction then generates a content-addressed local lock.
    localize_bound_scene(project,root)
    out=base/"game"
    seed=run_capture(base/"seed",driver,project,root,out,assets[0][0],assets[1][0],assets[0][1],assets[1][1],"author-only")
    assert "CompositionSaved," in seed and not out.exists()
    rows,feature_files=prepare_feature(project,asset,sources)
    assert assets[0][1]!=GLB_SHA
    before=tree(root);project_rel=project.relative_to(root);doc=json.loads(project.read_bytes());recipe=project.parent/doc["recipe"];recipe_rel=recipe.relative_to(root)
    env={k:v for k,v in os.environ.items() if not k.startswith("FATE_NATIVE_")};env.pop("DISPLAY",None);env.pop("WAYLAND_DISPLAY",None)
    xdg=base/"xdg";xdg.mkdir(mode=0o700);env.update(FATE_NATIVE_RENDERER="vulkan",LP_NUM_THREADS="1",XDG_RUNTIME_DIR=str(xdg))
    # Independent exact source witness, not a pin learned from the native
    # engine which we are about to authorize to run the causal diagnostic.
    explicit=copy.deepcopy(doc["additional_actors"][0]["character"]);explicit.pop("position_meters")
    assert len(feature_files)==8
    pin=hashlib.sha256(json.dumps({"binding":explicit,"dependencies":feature_files},
        sort_keys=True,separators=(",",":"),ensure_ascii=False,allow_nan=False).encode("utf-8")).hexdigest()
    cold=run_capture(base/"cold",room,"--check-project",project,env=env)
    pins=[x.split()[-1] for x in cold.splitlines() if x.startswith("Additional scene feature binding composition_npc ")]
    assert pins==[pin]
    env["FATE_NATIVE_SMOKE_SCENE_FEATURE_BINDING_SHA256"]=pin
    inventory_pin=pin_inventory(base,root)
    wrong=run_capture(base/"wrong-probe-pin",room,"--smoke-project-headless",project,env=dict(env,FATE_NATIVE_SMOKE_SCENE_FEATURE_BINDING_SHA256="0"*64),expected=1)
    assert "Scene feature causal smoke requires exact" in wrong and "AdditionalSceneFeatureFrame," not in wrong
    for tag in ("stale","omitted","physical"):
        own=base/("reject-"+tag)
        omitted=root/project_rel.parent/"features/wing-a.json"
        if tag=="omitted":
            def omit(directory,names):
                return [omitted.name] if Path(directory)==omitted.parent and omitted.name in names else []
            shutil.copytree(root,own,ignore=omit)
            assert tree(own)=={k:v for k,v in before.items() if k!=omitted.relative_to(root).as_posix()}
        else:shutil.copytree(root,own)
        p=own/project_rel;d=json.loads(p.read_bytes());actor=d["additional_actors"][0]["character"]
        if tag=="physical":actor["route_goal_meters"]=[3,0,2];dump(p,d)
        elif tag=="stale":
            m=p.parent/"features/wing-a.json";m.write_bytes(m.read_bytes()+b" ")
        held=tree(own)
        refusal=run_capture(base/("refusal-"+tag),room,"--check-project",p,env=env,expected=1)
        assert "Scene feature" in refusal and tree(own)==held
    assert tree(root)==before
    operator,stop=run_active_stop(base,room,inventory_pin,env)
    assert "ACTUAL_COMPOSED_EDITOR_OPERATOR" in operator and "ComposedOperatorFeatureRestored,"+pin in operator
    finite=operator.split("ComposedOperatorFinitePlay,",1)[0]
    active=operator.split("ComposedOperatorFinitePlay,",1)[1]
    play,metrics=verify_trace(finite,rig,sources,rows,pin,132)
    stopped,stop_metrics=verify_trace(active,rig,sources,rows,pin,4)
    assert stopped==play[:4]
    editor=[json.loads(x.split(",",1)[1]) for x in operator.splitlines() if x.startswith("ComposedOperatorFeatureInitial,")]
    assert editor==[play[0]["pose"]]
    causal=raster(finite,pin);edges=actions(finite)
    after=tree(root);assert {k for k in before if before[k]!=after.get(k)}=={recipe_rel.as_posix()} and set(after)==set(before)
    assert json.loads(project.read_bytes())==doc
    meta=json.loads((out/"bundle.json").read_bytes());bundles={x["path"]:x["sha256"] for x in meta["files"]}
    folder=Path("project")/project_rel.parent
    assert {k:v for k,v in bundles.items() if k.startswith((folder/"features").as_posix()+"/")}=={(folder/k).as_posix():v for k,v in feature_files.items()}
    assert all(sha(out/k)==v for k,v in bundles.items())
    direct=run_capture(base/"direct",room,"--smoke-project-headless",project,env=env)
    direct_rows,direct_metrics=verify_trace(direct,rig,sources,rows,pin,132)
    assert direct_rows==play and raster(direct,pin)==causal and actions(direct)==edges
    snap1=base/"world-direct.json";assert "restored a disk snapshot in a new process" in run_capture(base/"save-direct",room,"--check-save",project,snap1)
    hidden=root.rename(base/"source-hidden");relocated=out.rename(base/"relocated game");assert not root.exists()
    packaged=relocated/"bin"/("fate_native_room"+player.suffix);assert sha(packaged)==sha(player)
    run_capture(base/"bundle",packaged,"--check-bundle",env=env)
    packed=run_capture(base/"relocated",packaged,"--smoke-bundle-headless",env=env)
    packed_rows,packed_metrics=verify_trace(packed,rig,sources,rows,pin,132)
    assert packed_rows==play and raster(packed,pin)==causal and actions(packed)==edges
    cold_project=relocated/meta["project"];assert cold_project.read_bytes()==(hidden/project_rel).read_bytes()
    snap2=base/"world-relocated.json";assert "restored a disk snapshot in a new process" in run_capture(base/"save-relocated",room,"--check-save",cold_project,snap2)
    assert json.loads(snap1.read_bytes())["layout_sha256"]==json.loads(snap2.read_bytes())["layout_sha256"]
    assert tree(hidden)==after and all(sha(relocated/k)==v for k,v in bundles.items())
    verify_source(repo)
    receipt={"binding_sha256":pin,"actual_editor_play":metrics,"active_stop":stop,"active_stop_pose":stop_metrics,
        "actual_direct":direct_metrics,"actual_source_hidden_relocated":packed_metrics,"actual_same_world_raster":causal,
        "exact_editor_pose_restored":True,"exact_feature_files":feature_files,"source_hidden":True,"primary_actions":edges,
        "project_sha256":sha(cold_project),"package_file_count":len(bundles),"physical_scene_feature_actor":False,"art_accepted":False}
    dump(base/"receipt.json",receipt);print(json.dumps(receipt,sort_keys=True))

if __name__=="__main__":
    assert len(sys.argv)==5
    driver,room,player,repo=(Path(x).resolve(strict=True) for x in sys.argv[1:])
    base=Path(tempfile.mkdtemp(prefix="fate-composed-operator-")).resolve()
    print("Retained scene feature product fixture:",base,flush=True)
    run(driver,room,player,repo,base)
