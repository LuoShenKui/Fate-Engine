#!/usr/bin/env python3
"""Private original full scene -> explicit read-only physical closure audit.
Actual signed inputs retained; no Jolt/render or staging of v2."""
import copy
import hashlib
import importlib.util
import json
import math
import os
from pathlib import Path
import shutil
import queue
import threading
import subprocess
import sys
import tempfile

PIN="78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6"
GLB="b7dadcf02a7a91860bc2f12f80352b33201560869dbb77fa572037c4cc40b4a4"
MATERIAL="6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f"
def sha(p):
    with p.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
def dump(p,x):p.write_text(json.dumps(x,sort_keys=True,indent=2)+"\n",encoding="utf-8")
def read(p):return json.loads(p.read_text(encoding="utf-8"))
def inventory(root):return {p.relative_to(root).as_posix():sha(p) for p in root.rglob("*") if p.is_file()}
def run(exe,mode,project,expected,want=None):
    before=inventory(project.parent)
    r=subprocess.run([str(exe),mode,str(project),expected],capture_output=True,text=True,timeout=90)
    assert inventory(project.parent)==before,"unexpected audit write"
    if want:
        assert r.returncode==1 and want in r.stderr,(want,r.returncode,r.stdout,r.stderr)
        return
    assert r.returncode==0,(r.returncode,r.stdout,r.stderr)
    return json.loads(r.stdout) if mode in ("audit","physical-owner") else r.stdout.strip()

def retained_owner(exe,project,reviewed,dependency):
    # Reuse the existing bounded private clone. Rename the whole restored
    # clone for a truly fresh relocated load in the same native process;
    # do not copy the 27MB source again or touch the original assets.
    root=project.parent;relocated=root.with_name(root.name+"-relocated")
    assert not relocated.exists();baseline=inventory(root);raw=dependency.read_bytes()
    proc=subprocess.Popen([str(exe),"physical-owner-retained",str(project),reviewed],
        stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
    def line():
        reply=queue.Queue(maxsize=1)
        reader=threading.Thread(target=lambda:reply.put(proc.stdout.readline()),daemon=True)
        reader.start()
        try:text=reply.get(timeout=90)
        except queue.Empty as exc:raise AssertionError("owner test handshake timed out") from exc
        reader.join();assert text,"owner test unexpectedly ended"
        return text.strip()
    try:
        first=json.loads(line());assert inventory(root)==baseline
        dependency.write_bytes(raw+b" ")
        proc.stdin.write("source-mutated\n");proc.stdin.flush()
        assert line()=="retained-stale-source-refused"
        dependency.write_bytes(raw);assert inventory(root)==baseline
        root.rename(relocated)
        out,err=proc.communicate(str(relocated/project.name)+"\n",timeout=90)
        assert proc.returncode==0 and out.strip()=="relocated-distinct-owner-exact",(proc.returncode,out,err)
        assert inventory(relocated)==baseline
        return first
    finally:
        if proc.poll() is None:proc.kill();proc.communicate()
        if relocated.exists():relocated.rename(root)
        if dependency.read_bytes()!=raw:dependency.write_bytes(raw)
        assert inventory(root)==baseline

def stage_basic_door(repo,root,original,original_recipe,doc,project,interactive=False):
    # Existing exact reviewed selected basic Door fixture (no Trigger or links).
    recipe=root/original["recipe"];lock=root/original["brick_lockfile"]
    raw_recipe=recipe.read_bytes();raw_lock=lock.read_bytes()
    (root/"door").mkdir();door=root/"door/manifest.json"
    shutil.copyfile(repo/"systems/brick/packages/door/manifest.json",door)
    new_recipe=copy.deepcopy(original_recipe);new_recipe["steps"]=[{"brick":"door","instance_id":"diagnostic-door","position_meters":[4.5,-.15,2.4],"params":{"locked":True}}]
    if interactive:
        # Separate explicit reviewed B3 fixture: nearer panel across the
        # player's corridor and independently unlocked remote Door. Keep the
        # original B2 fixture and all source geometry/actors unchanged.
        new_recipe["steps"]=[{"brick":"door","instance_id":"interactive-door","position_meters":[1.9,-.15,1.2],"params":{"locked":True}},
            {"brick":"door","instance_id":"remote-door","position_meters":[4.5,-.15,2.4],"params":{"locked":False}}]
    new_lock=read(repo/"native/fixtures/navigation.brick.lock.json");new_lock["packages"][0]["source"]["uri"]="file://door"
    dump(recipe,new_recipe);dump(lock,new_lock)
    variant=copy.deepcopy(doc);variant["dependency_sha256"].update({original["recipe"]:sha(recipe),original["brick_lockfile"]:sha(lock),"door/manifest.json":sha(door)})
    dump(project,variant)
    return recipe,lock,raw_recipe,raw_lock,door,variant

def main(repo,exe,source,session_only=False,basic_door=False,interactive=False,interactive_viewport=False,player_window=False,player_headless=False,player_2x=False,player_static=False,player_cast=False,player_exact=False,player_mask=False,player_package=False,player_causal=False,package_causal=False,nearest_door=False,bounded_cpu=False,bounded_viewport=False,bounded_shadow_viewport=False,bounded_tagged_cpu=False,bounded_tagged_viewport=False,bounded_player=False,bounded_player_window=False,bounded_tagged_shadow_viewport=False,bounded_editor_roster=False,bounded_editor_roster_ui=False,bounded_tagged_shadow_2x=False,bounded_tagged_player=False):
    assert sha(source)==PIN,"expected exact private original signed physical source"
    stage_spec=importlib.util.spec_from_file_location("native_stage",repo/"native/stage_native_project.py")
    stage=importlib.util.module_from_spec(stage_spec);stage_spec.loader.exec_module(stage)
    original_inventory=inventory(source.parent)
    original=read(source);original_recipe=read(source.parent/original["recipe"])
    c=original["character"]
    assert sha(source.parent/c["material_profile"]["path"])==MATERIAL
    assert read(source.parent/c["asset_manifest"])["runtime"]["sha256"]==GLB
    # Existing v1 private-owner closure collector enumerates consumed source
    # inputs. No new package, no public redistribution, no recursive copy.
    collector=stage.Closure(source.parent,owner_internal_original=True)
    entry=collector.collect(source)
    with tempfile.TemporaryDirectory(prefix="fate-v2-physical-") as d:
        root=Path(d).resolve();copied_bytes=0
        for name,expected in collector.inputs.items():
            src=source.parent/name;dst=root/name
            copied_bytes+=src.stat().st_size;assert copied_bytes<=30*1024*1024,"private closure copy exceeds bounded fixture budget"
            dst.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(src,dst);assert sha(dst)==expected
        old=root/entry
        if not session_only:run(exe,"legacy",old,"-")
        def character(primary,start=None):
            x=copy.deepcopy(c);x.pop("binding");offset=x.pop("position_meters")
            x["asset_manifest_sha256"]=sha(root/x["asset_manifest"])
            if primary:
                x["placement"]={"kind":"player","world_spawn_meters":original_recipe["player_spawn_meters"],
                    "model_offset_meters":offset,"heading":"recipe-spawn-facing"}
            else:
                x["locomotion"].pop("player_speed_mps",None)
                x["placement"]={"kind":"routed","start_meters":start,"goal_meters":[start[0]-2.8,start[1],start[2]],"heading":"route-derived"}
            return x
        doc=copy.deepcopy(original);doc["version"]=2;doc["profile"]="humanoid-routed-physical"
        doc["character"]=character(True)
        doc["additional_actors"]=[{"id":i,"support_sole_material":"Fate_BaseBody_Neutral","character":character(False,start)}
            for i,start in (("beta",[-8,-.1,-1.4]),("alpha",[-4,-.1,1.4]))]
        doc["dependency_sha256"]={name.as_posix():digest for name,digest in collector.inputs.items() if name!=entry}
        project=root/"physical-v2.audit.json";dump(project,doc);reviewed=sha(project);baseline=inventory(root)
        if bounded_cpu or bounded_viewport or bounded_player or bounded_editor_roster or bounded_editor_roster_ui or bounded_tagged_player:
            # Same private original byte closure, explicit new profile and
            # separately reviewed exact descriptor for each actual count.
            # No in-memory Project mutation or fake actors.
            old_trio=copy.deepcopy(doc)
            bounded=copy.deepcopy(doc);bounded["profile"]="humanoid-routed-physical-cpu-bounded"
            alpha=next(e for e in doc["additional_actors"] if e["id"]=="alpha")
            beta=next(e for e in doc["additional_actors"] if e["id"]=="beta")
            gamma={"id":"gamma","support_sole_material":"Fate_BaseBody_Neutral","character":character(False,[7,-.1,-1.4])}
            gamma["character"]["placement"]["goal_meters"]=[7,-.1,1.2]
            if bounded_editor_roster_ui:
                from native_reviewed_actor_roster_ui_fixture import run_ui
                candidates=[]
                for index,peers in enumerate(([],[alpha],[beta,alpha],[gamma,beta,alpha]),1):
                    bounded["additional_actors"]=peers
                    candidate=root/f"roster-{index}.project.json";dump(candidate,bounded)
                    candidates.append((candidate,sha(candidate)))
                before=inventory(root)
                run_ui(repo,exe,candidates,root/original["recipe"],bounded["fidelity"]["default"])
                assert inventory(root)==before and inventory(source.parent)==original_inventory
                print("Actual roster UI external candidate and original input inventories unchanged")
                return
            if bounded_editor_roster:
                dump(project,old_trio)
                run(exe,"editor-roster",project,sha(project),"Verified bounded CPU owner requires")
                for peers in ([],[alpha],[beta,alpha],[gamma,beta,alpha]):
                    bounded["additional_actors"]=peers;dump(project,bounded);review=sha(project)
                    actual=json.loads(run(exe,"editor-roster",project,review))
                    rows=actual["rows"]
                    ordered=sorted(peers,key=lambda p:p["id"])
                    assert actual["reviewed_sha"]==review and not actual["render_admitted"]
                    assert [r["id"] for r in rows]==["primary",*[p["id"] for p in ordered]]
                    assert actual["selected_fidelity"]==bounded["fidelity"]["default"]
                    assert rows[0]["primary"] and rows[0]["route_goal"] is None
                    same_vector=lambda a,b:len(a)==len(b)==3 and all(math.isclose(x,y,rel_tol=0.,abs_tol=1e-6) for x,y in zip(a,b))
                    assert same_vector(rows[0]["world_start"],bounded["character"]["placement"]["world_spawn_meters"])
                    assert same_vector(rows[0]["model_offset"],bounded["character"]["placement"]["model_offset_meters"])
                    for r,p in zip(rows[1:],ordered):
                        assert not r["primary"] and same_vector(r["world_start"],p["character"]["placement"]["start_meters"])
                        assert same_vector(r["route_goal"],p["character"]["placement"]["goal_meters"])
                    assert all(r["runtime_sha256"]==GLB and r["material_sha256"]==MATERIAL for r in rows)
                run(exe,"editor-roster",project,"0"*64,"reviewed Project digest mismatch")
                dependency=root/original["recipe"];raw=dependency.read_bytes()
                try:
                    dependency.write_bytes(raw+b" ")
                    run(exe,"editor-roster",project,review,"dependency digest mismatch")
                finally:dependency.write_bytes(raw)
                assert inventory(source.parent)==original_inventory
                print("Reviewed editor roster actual helper: four exact rosters, external SHA and stale closure refused; no writes")
                return
            if bounded_tagged_player:
                from bounded_tagged_fixture import stage_variants
                env=os.environ.copy()
                for key in ("DISPLAY","WAYLAND_DISPLAY","SDL_VIDEODRIVER"):env.pop(key,None)
                cli="--smoke-reviewed-play-bounded-headless-tagged-2x"
                def checked(args,want=None):
                    before=inventory(root)
                    actual=subprocess.run([str(exe),*args],capture_output=True,text=True,timeout=240,env=env)
                    print(actual.stdout,end="");print(actual.stderr,end="",file=sys.stderr)
                    assert inventory(root)==before
                    if want is not None:
                        assert actual.returncode!=0 and want in actual.stderr and "ReviewedBoundedTaggedPlayer active=" not in actual.stdout,(actual.returncode,actual.stderr,want)
                    else:assert actual.returncode==0,(actual.returncode,actual.stderr)
                    return actual.stdout
                dump(project,old_trio)
                checked([cli,str(project),sha(project),"doorless"],"Verified bounded CPU owner requires")
                bounded["additional_actors"]=[]
                dump(project,bounded)
                checked([cli,str(project),sha(project),"doorless"],"requires legal assigned bangs/reveal/ranks")
                source_paths,tagged=stage_variants(root,bounded["character"],("primary","alpha","beta","gamma"),sha,dump)
                for n,peers in ((1,[]),(2,[alpha]),(3,[beta,alpha]),(4,[gamma,beta,alpha])):
                    bounded["additional_actors"]=peers
                    trial=copy.deepcopy(bounded);closure=trial["dependency_sha256"]
                    for name in source_paths:del closure[name]
                    for id,actor in [("primary",trial["character"])]+[(p["id"],p["character"]) for p in trial["additional_actors"]]:
                        binding,deps=tagged[id];actor.update(binding);closure.update(deps)
                    dump(project,trial);review=sha(project)
                    result=checked([cli,str(project),review,"doorless"])
                    assert f"ReviewedBoundedTaggedPlayerActual count={n},hard_maps={n},caster_maps={n}," in result
                    assert f"ReviewedBoundedPlayerActual count={n},directed_peer_pairs={n*(n-1)}," in result
                    assert "production_admitted=false,render_admitted=false" in result and "ReviewedPlayerOffscreen moved_rgb_pixels=" in result
                    rows=[];actors={}
                    for line in result.splitlines():
                        if line.startswith("ReviewedBoundedTagged2xResolve "):
                            rows.append(dict(x.split("=",1) for x in line.removeprefix("ReviewedBoundedTagged2xResolve ").split(",")))
                        if line.startswith("ReviewedBoundedPlayerActor id="):
                            role=dict(x.split("=",1) for x in line.removeprefix("ReviewedBoundedPlayerActor ").split(","))
                            actors[role["id"]]=role
                    assert len(rows)==3 and [r["logical"] for r in rows]==["768x432","768x432","640x360"]
                    assert [r["raster"] for r in rows]==["1536x864","1536x864","1280x720"]
                    assert all(int(r["mixed"])>=16 and int(r["max_error"])<=1 and int(r["nonuniform"])>=16 for r in rows)
                    assert all(int(a["tick"])<int(b["tick"]) and int(a["frame"])<int(b["frame"]) and int(a["revision"])<int(b["revision"]) for a,b in zip(rows,rows[1:]))
                    assert set(actors)=={"primary",*(p["id"] for p in peers)}
                    assert all(float(r["travel"])>=(.14 if id=="primary" else .02) and int(r["cloth_steps"])>=2*int(r["exposure"]) for id,r in actors.items())
                checked([cli,str(project),"0"*64,"doorless"],"reviewed Project digest mismatch")
                checked([cli,str(project),review,"interactive-basic-door"],"requires PROJECT REVIEWED_SHA doorless")
                checked(["--smoke-reviewed-play-bounded-headless",str(project),review,"doorless"],"Bounded 1x inspection rejects authored face layers")
                checked(["--reviewed-play-bounded",str(project),review,"doorless"],"Bounded 1x inspection rejects authored face layers")
                checked(["--check-project",str(project)],"Fate Project: unsupported version")
                assert inventory(source.parent)==original_inventory
                return
            if bounded_player:
                env=os.environ.copy()
                if not bounded_player_window:
                    for key in ("DISPLAY","WAYLAND_DISPLAY","SDL_VIDEODRIVER"):env.pop(key,None)
                cli="--smoke-reviewed-play-bounded" if bounded_player_window else "--smoke-reviewed-play-bounded-headless"
                def checked(args,want=None):
                    before=inventory(root)
                    result=subprocess.run([str(exe),*args],capture_output=True,text=True,timeout=150,env=env)
                    print(result.stdout,end="");print(result.stderr,end="",file=sys.stderr)
                    assert inventory(root)==before,"actual bounded Player wrote private source"
                    if want is not None:
                        assert result.returncode!=0 and want in result.stdout+result.stderr,(result.returncode,result.stderr,want)
                    else:assert result.returncode==0,(result.returncode,result.stderr)
                    return result.stdout
                dump(project,old_trio)
                checked([cli,str(project),sha(project),"doorless"],"Verified bounded CPU owner requires")
                for n,peers in ((1,[]),(2,[alpha]),(3,[beta,alpha]),(4,[gamma,beta,alpha])):
                    bounded["additional_actors"]=peers;dump(project,bounded);review=sha(project)
                    result=checked([cli,str(project),review,"doorless"])
                    assert f"ReviewedBoundedPlayerActual count={n},directed_peer_pairs={n*(n-1)}," in result
                    assert "production_admitted=false,render_admitted=false" in result
                    if bounded_player_window:
                        assert "ReviewedBoundedWindowChecks stale=1,wrong_size=1,duplicate=1,resize_withheld=1,sdl_close=1" in result
                        assert "ReviewedBoundedWindow displayed_revision=" in result and "size=640x360" in result
                        assert "actual SDL/Vulkan window acknowledgements=" in result and "ReviewedPlayerOffscreen moved_rgb_pixels=" not in result
                    else:assert "ReviewedPlayerOffscreen moved_rgb_pixels=" in result
                    roles={}
                    for line in result.splitlines():
                        if line.startswith("ReviewedBoundedPlayerActor id="):
                            row=dict(x.split("=",1) for x in line.removeprefix("ReviewedBoundedPlayerActor ").split(","))
                            roles[row["id"]]=row
                    assert set(roles)=={"primary",*(p["id"] for p in peers)}
                    for id,row in roles.items():
                        assert float(row["travel"])>=(.14 if id=="primary" else .02) and int(row["cloth_steps"])>=2*int(row["exposure"])
                checked([cli,str(project),"0"*64,"doorless"],"reviewed Project digest mismatch")
                checked(["--smoke-reviewed-play-headless",str(project),review,"doorless"],"Verified physical scene owner requires")
                # The explicit live route now uses the reviewed token consumer;
                # headless regressions must not attempt a valid OS-window launch.
                checked(["--reviewed-play-bounded",str(project),"0"*64,"doorless"],"reviewed Project digest mismatch")
                checked(["--reviewed-play-bounded",str(project),review,"interactive-basic-door"],"requires PROJECT REVIEWED_SHA doorless")
                checked([cli,str(project),review,"interactive-basic-door"],"requires PROJECT REVIEWED_SHA doorless")
                # Existing normal Project route remains fail-closed for V2.
                checked(["--check-project",str(project)],"Fate Project: unsupported version")
                # Exact legal tagged physical source is still outside this
                # ordinary no-shadow renderer route, before Vulkan init.
                from bounded_tagged_fixture import stage_variants
                source_paths,tagged=stage_variants(root,bounded["character"],("primary",),sha,dump)
                trial=copy.deepcopy(bounded);trial["additional_actors"]=[]
                for name in source_paths:del trial["dependency_sha256"][name]
                binding,deps=tagged["primary"];trial["character"].update(binding);trial["dependency_sha256"].update(deps)
                dump(project,trial)
                checked([cli,str(project),sha(project),"doorless"],"Bounded 1x inspection rejects authored face layers")
                assert inventory(source.parent)==original_inventory
                return
            if bounded_tagged_cpu or bounded_tagged_viewport:
                from bounded_tagged_fixture import stage_variants
                source_paths,tagged=stage_variants(root,bounded["character"],("primary","alpha","beta","gamma"),sha,dump)
                reference=root/"bounded-untagged.audit.json"
                for n,peers in ((1,[]),(2,[alpha]),(3,[beta,alpha]),(4,[gamma,beta,alpha])):
                    bounded["additional_actors"]=peers;dump(reference,bounded);reference_sha=sha(reference)
                    trial=copy.deepcopy(bounded)
                    closure=trial["dependency_sha256"]
                    for name in source_paths:del closure[name]
                    for id,actor in [("primary",trial["character"])]+[(p["id"],p["character"]) for p in trial["additional_actors"]]:
                        binding,deps=tagged[id];actor.update(binding);closure.update(deps)
                    dump(project,trial);review=sha(project);before=inventory(root)
                    env=None
                    if bounded_tagged_viewport:
                        env=os.environ.copy()
                        for key in ("DISPLAY","WAYLAND_DISPLAY","SDL_VIDEODRIVER"):env.pop(key,None)
                    result=subprocess.run([str(exe),str(project),review,str(n),"--physical-tag-shadows-2x" if bounded_tagged_shadow_2x else "--physical-tag-shadows" if bounded_tagged_shadow_viewport else "--physical-tags" if bounded_tagged_viewport else "--tagged",str(reference),reference_sha],
                        capture_output=True,text=True,timeout=700 if bounded_tagged_shadow_2x else 500 if bounded_tagged_shadow_viewport else 280 if bounded_tagged_viewport else 250,env=env)
                    print(result.stdout,end="");print(result.stderr,end="",file=sys.stderr)
                    assert result.returncode==0 and inventory(root)==before,(result.returncode,result.stderr,n)
                assert inventory(source.parent)==original_inventory
                return
            def run_bound(descriptor,mode,expected=None):
                dump(project,descriptor);review=sha(project);before=inventory(root)
                env=None
                if bounded_viewport:
                    env=os.environ.copy()
                    for key in ("DISPLAY","WAYLAND_DISPLAY","SDL_VIDEODRIVER"):env.pop(key,None)
                result=subprocess.run([str(exe),str(project),expected or review,mode]+(["--shadows"] if bounded_shadow_viewport else []),capture_output=True,text=True,timeout=280 if bounded_shadow_viewport else 180 if bounded_viewport else 90,env=env)
                print(result.stdout,end="");print(result.stderr,end="",file=sys.stderr)
                assert result.returncode==0 and inventory(root)==before,(result.returncode,result.stderr,mode)
            if not bounded_viewport:run_bound(old_trio,"--old-trio")
            for n,peers in ((1,[]),(2,[alpha]),(3,[beta,alpha]),(4,[gamma,beta,alpha])):
                bounded["additional_actors"]=peers
                run_bound(bounded,str(n))
            if bounded_viewport:
                assert inventory(source.parent)==original_inventory
                return
            for bad,mode in (
                ([gamma,beta,alpha,{**copy.deepcopy(alpha),"id":"extra"}],"--reject-count"),
                ([alpha,copy.deepcopy(alpha)],"--reject-id"),
                ([{**copy.deepcopy(alpha),"id":"primary"}],"--reject-id"),
                ([alpha,{**copy.deepcopy(alpha),"id":"different"}],"--reject-placement"),
            ):
                trial=copy.deepcopy(bounded);trial["additional_actors"]=bad
                run_bound(trial,mode)
            trial=copy.deepcopy(old_trio);trial["additional_actors"]=[]
            run_bound(trial,"--reject-old-cardinality")
            # Wrong source SHA and unconsumed reviewed closure member.
            run_bound(bounded,"--reject-sha","0"*64)
            recipe_path=root/original["recipe"];recipe_raw=recipe_path.read_bytes()
            try:
                recipe_path.write_bytes(recipe_raw+b" ")
                run_bound(bounded,"--reject-dependency")
            finally:recipe_path.write_bytes(recipe_raw)
            extra=root/"unconsumed.dat";extra.write_bytes(b"unconsumed")
            trial=copy.deepcopy(bounded);trial["dependency_sha256"]["unconsumed.dat"]=sha(extra)
            run_bound(trial,"--reject-unconsumed");extra.unlink()
            # Actual distinct signed route start overlaps player capsule;
            # decoder may audit walkability, actual Jolt admission must refuse.
            trial=copy.deepcopy(bounded);trial["additional_actors"]=[copy.deepcopy(alpha)]
            trial["additional_actors"][0]["character"]["placement"]["start_meters"]=[2.7,-.1,0]
            run_bound(trial,"--reject-overlap")
            # Existing physical basic Door source is not new doorless profile.
            recipe,lock,raw_recipe,raw_lock,door,variant=stage_basic_door(repo,root,original,original_recipe,bounded,project,False)
            try:run_bound(variant,"--reject-door")
            finally:recipe.write_bytes(raw_recipe);lock.write_bytes(raw_lock);door.unlink();(root/"door").rmdir()
            assert inventory(source.parent)==original_inventory
            return
        player_host=player_window or player_headless
        player_env=None
        if player_headless:
            player_env=os.environ.copy()
            for key in ("DISPLAY","WAYLAND_DISPLAY","SDL_VIDEODRIVER"):player_env.pop(key,None)
        def player_args(project,expected,mode):
            args=[str(exe),"--smoke-reviewed-play-headless-exact-classic-causal" if player_causal else "--smoke-reviewed-play-headless-exact-classic-mask-diagnostic" if player_mask else "--smoke-reviewed-play-headless-exact-classic" if player_exact else "--smoke-reviewed-play-headless-2x-world-actor-shadows" if player_cast else "--smoke-reviewed-play-headless-2x-static-world-shadow" if player_static else "--smoke-reviewed-play-headless-2x" if player_2x else "--smoke-reviewed-play-headless" if player_headless else "--smoke-reviewed-play",str(project),expected,mode]
            if mode=="interactive-basic-door":args.append("interactive-door")
            return args
        def player_negative(args,text):
            result=subprocess.run(args,capture_output=True,text=True,timeout=45,env=player_env)
            assert result.returncode!=0 and text in result.stdout+result.stderr,(result.returncode,result.stdout,result.stderr)
        if session_only:
            if basic_door or interactive:
                recipe,lock,raw_recipe,raw_lock,door,variant=stage_basic_door(repo,root,original,original_recipe,doc,project,interactive)
                selected_sha=sha(project);selected_inventory=inventory(root)
                assert selected_sha!=reviewed
                try:
                    if nearest_door:
                        # Distinct reviewed fixture names, not a runtime
                        # mutation of original signed source or any pose.
                        original_selected=read(recipe);variant=copy.deepcopy(variant)
                        changed=copy.deepcopy(original_selected)
                        changed["steps"][0]["instance_id"]="entry-east";changed["steps"][1]["instance_id"]="shop-west"
                        for tie in (False,True):
                            if tie:changed["steps"][1]["position_meters"]=[1.9,-.15,-1.2]
                            dump(recipe,changed);variant["dependency_sha256"][original["recipe"]]=sha(recipe);dump(project,variant)
                            before=inventory(root)
                            actual=subprocess.run([str(exe),str(project),sha(project),"--nearest-tie" if tie else "--nearest"],capture_output=True,text=True,timeout=180)
                            print(actual.stdout,end="");print(actual.stderr,end="",file=sys.stderr)
                            assert actual.returncode==0 and inventory(root)==before,(actual.returncode,actual.stderr)
                        assert inventory(source.parent)==original_inventory
                        return
                    if player_package:
                        from test_reviewed_package import check
                        check(repo,exe,project,selected_sha,causal=package_causal)
                        assert inventory(root)==selected_inventory and inventory(source.parent)==original_inventory,"private package unexpectedly wrote staged or original signed closure"
                        return
                    args=[str(exe),str(project),selected_sha]
                    if not interactive:args.extend(["--basic-door",reviewed])
                    if interactive_viewport:args.append("--interactive-door")
                    if player_host:
                        args=player_args(project,selected_sha,"interactive-basic-door")
                        player_negative(player_args(project,"0"*64,"interactive-basic-door"),"reviewed Project digest mismatch")
                        player_negative(player_args(project,selected_sha,"doorless"),"Reviewed Player requires PROJECT" if player_2x else "doorless player-plus-two-routes")
                        player_negative(args[:-1]+["absent-door"],"explicit existing signed Door ID")
                    actual=subprocess.run(args,capture_output=True,text=True,timeout=840 if player_exact else 480 if interactive_viewport or player_host else 180,env=player_env)
                    assert inventory(root)==selected_inventory,"basic Door session unexpectedly wrote reviewed closure"
                    if interactive and not interactive_viewport and not player_host and actual.returncode==0:
                        # Independently reviewed hazardous initial poses, not
                        # in-memory actor/Project changes. Player then peer.
                        positive_recipe=recipe.read_bytes();positive_doc=project.read_bytes()
                        try:
                            for hinge in ([1.90,-.15,0],[-4.75,-.15,1.4]):
                                negative_recipe=read(recipe);negative_recipe["steps"][0]["position_meters"]=hinge
                                dump(recipe,negative_recipe);negative=copy.deepcopy(variant)
                                negative["dependency_sha256"][original["recipe"]]=sha(recipe);dump(project,negative)
                                neg_inventory=inventory(root)
                                neg=subprocess.run([str(exe),str(project),sha(project),"--reject-overlap"],capture_output=True,text=True,timeout=90)
                                print(neg.stdout,end="");print(neg.stderr,end="",file=sys.stderr)
                                assert neg.returncode==0 and inventory(root)==neg_inventory,"actual overlapping initial collider did not fail closed"
                                recipe.write_bytes(positive_recipe);project.write_bytes(positive_doc)
                        finally:recipe.write_bytes(positive_recipe);project.write_bytes(positive_doc)
                        assert inventory(root)==selected_inventory
                finally:
                    recipe.write_bytes(raw_recipe);lock.write_bytes(raw_lock);door.unlink();(root/"door").rmdir();dump(project,doc)
            else:
                selected_sha=reviewed
                if player_host:
                    args=player_args(project,reviewed,"doorless")
                    player_negative(player_args(project,"0"*64,"doorless"),"reviewed Project digest mismatch")
                    player_negative(player_args(project,reviewed,"interactive-basic-door"),"requires only reviewed basic Door")
                    player_negative([str(exe),"--view-project",str(project)],"Fate Project")
                    actual=subprocess.run(args,capture_output=True,text=True,timeout=480,env=player_env)
                else:actual=subprocess.run([str(exe),str(project),reviewed],capture_output=True,text=True,timeout=180)
            assert inventory(root)==baseline and inventory(source.parent)==original_inventory,"session unexpectedly wrote source"
            print(actual.stdout,end="");print(actual.stderr,end="",file=sys.stderr)
            assert actual.returncode==0,(actual.returncode,actual.stderr)
            if player_mask:
                assert actual.stdout.count("ReviewedPlayer2xResolve tick=")==2
                assert actual.stdout.count("ReviewedPlayerCastUnion tick=")==2
                assert actual.stdout.count("ReviewedPlayerMask restored ")==4
                assert actual.stdout.count("ReviewedPlayerMask original replay exact ")==2
                assert "ReviewedPlayerMask diagnostic only; strict signed direct failure remains" in actual.stdout
            elif player_host:
                if player_headless:
                    assert "ReviewedPlayer actual offscreen Vulkan committed frames=" in actual.stdout
                    assert actual.stdout.count("ReviewedPlayerOffscreen tick=")==(27 if player_exact else 6 if player_cast else 8 if player_static else 4 if player_2x else 3) and "ReviewedPlayerOffscreen moved_rgb_pixels=" in actual.stdout
                    if player_2x:
                        assert actual.stdout.count("ReviewedPlayer2xResolve tick=")==(27 if player_exact else 6 if player_cast else 8 if player_static else 4)
                        assert "ReviewedPlayer2x actual open Door scene tick=" in actual.stdout
                        assert "raster=1536x864" in actual.stdout and "raster=1280x720" in actual.stdout
                    if player_cast:
                        assert actual.stdout.count("ReviewedPlayerCastUnion tick=")==(6 if player_exact else 2)
                        assert actual.stdout.count("ReviewedPlayerCastRole tick=")==(18 if player_exact else 6) and actual.stdout.count("ReviewedPlayerCastActor tick=")==(18 if player_exact else 6)
                        if player_causal:
                            assert actual.stdout.count("direct_all_roles=1")==2 and actual.stdout.count("direct_all_roles=0")==2
                            assert actual.stdout.count("ReviewedPlayerMask restored ")==4 and actual.stdout.count("ReviewedPlayerMask original replay exact ")==2
                            lines=[line.removeprefix("ReviewedClassicCausalReceipt ") for line in actual.stdout.splitlines() if line.startswith("ReviewedClassicCausalReceipt ")]
                            assert len(lines)==1
                            causal=json.loads(lines[0])
                            assert causal["project_sha256"]==selected_sha and causal["strict_direct_visibility"] is False and causal["causal_correctness"] is True
                            assert causal["direct"]==14 and causal["proved_static_masked"]==4 and len(causal["roles"])==18
                            assert causal["production_admitted"] is False and causal["render_admitted"] is False
                        elif player_exact:assert actual.stdout.count("direct_all_roles=1")==4
                        assert "ReviewedPlayerCast world-only moved Door raw pixels=" in actual.stdout
                    elif player_static:
                        assert actual.stdout.count("ReviewedPlayerStaticCausality tick=")==2
                        assert "ReviewedPlayerStatic world-only moved Door pixels=" in actual.stdout
                    assert "size=768x432" in actual.stdout and "size=640x360" in actual.stdout
                    assert "actual SDL/Vulkan window acknowledgements=" not in actual.stdout
                else:assert "ReviewedPlayer actual SDL/Vulkan window acknowledgements=" in actual.stdout
                if interactive:assert actual.stdout.count("ReviewedPlayerDoor tick=")==6

            print(json.dumps({"profile":"humanoid-routed-physical","project_sha256":selected_sha,
                "source_project_sha256":PIN,"copy_bytes":copied_bytes,"source_unchanged":True,
                "basic_door_initial_state_only":basic_door,"interactive_basic_door":interactive,"actual_cpu_session":True,"render_admitted":False,**({"interactive_diagnostic_viewport":True} if interactive_viewport else {}),**({"reviewed_player_window":True} if player_window else {}),**({"reviewed_player_headless":True} if player_headless else {}),**({"reviewed_player_2x_no_shadow":True} if player_2x and not player_static else {}),**({"reviewed_player_2x_static_world_shadow":True} if player_static and not player_cast else {}),**({"reviewed_player_2x_world_actor_shadows":True} if player_cast and not player_exact else {}),**({"reviewed_player_exact_selected_classic":True} if player_exact and not player_mask and not player_causal else {}),**({"reviewed_player_exact_classic_causal_only":True,"strict_direct_visibility":False} if player_causal else {}),**({"reviewed_player_mask_diagnostic_only":True} if player_mask else {})},sort_keys=True))
            return
        receipt=run(exe,"audit",project,reviewed)
        assert receipt["profile"]=="humanoid-routed-physical" and receipt["project_sha256"]==reviewed
        assert receipt["closure_verified"] is True and receipt["decoded_profile_valid"] is True
        assert receipt["recast_route_checked"] is True and receipt["jolt_executed"] is False and receipt["render_executed"] is False
        assert receipt["production_admitted"] is False
        assert receipt["dependency_sha256"]==doc["dependency_sha256"] and set(receipt["actors"])=={"primary","alpha","beta"}
        assert receipt["render_capability_status"]=="blocked_unsupported" and receipt["selected_fidelity"]=="classic-cel"
        assert any("runtime_supersample" in x for x in receipt["render_blockers"]) and any("actor_cast" in x for x in receipt["render_blockers"])
        assert len(receipt["static_instances"])==14 and len(receipt["fidelity"])==3 and receipt["bricks"]==[]
        selected=next(x for x in receipt["fidelity"] if x["id"]==receipt["selected_fidelity"])
        assert selected["runtime_supersample"] and selected["actor_cast"]
        for id,row in receipt["actors"].items():
            assert row["glb_sha256"]==GLB and row["material_sha256"]==MATERIAL and row["identity_sha256"] is None
            assert row["motion_sha256_by_role"]=={role:c["locomotion"][role]["sha256"] for role in ("idle","move","air")}
            garment=row["garment"];assert garment["material"]=="Fate_Original_Pleated_Skirt" and garment["vertex_count"]==9222
            assert garment["jolt_cloth"] and not garment["authored_cage"] and not garment["under_layer"] and not garment["follow_presented_pose"]
            assert all(len(garment[k])==64 for k in ("body_indices_sha256","garment_indices_sha256","mask_sha256"))
            assert math.isfinite(row["initial_heading_radians"])
            if id=="primary":
                assert row["placement"]["world_spawn_meters"]==original_recipe["player_spawn_meters"]
                assert all(abs(a-b)<1e-7 for a,b in zip(row["decoded_character_position"],[0,-.02,0],strict=True))
            else:
                assert row["recast_route"]["points"]>0 and row["support_sole_material"]=="Fate_BaseBody_Neutral"
        assert run(exe,"audit",project,reviewed)==receipt
        owner=run(exe,"physical-owner",project,reviewed)
        assert owner["receipt"]==receipt and owner["render_admission_allowed"] is False
        assert "No exact selected Fidelity application API" in owner["render_admission_reason"]
        assert owner["selected_fidelity_requests_shadows"] and owner["selected_fidelity_runtime_supersample"]
        assert owner["selected_fidelity_viewport_samples"]==selected["viewport_samples"]==1
        assert owner["selected_actor_moods"]==owner["selected_scene_moods"]==4
        assert owner["render_vertices"]==receipt["geometry_counts"]["render_vertices"]
        assert owner["collision_triangles"]==receipt["geometry_counts"]["collision_triangles"]
        assert owner["static_partition_count"]==receipt["geometry_counts"]["collision_partition_boundaries"]
        assert all(len(owner[k])==64 for k in ("render_geometry_sha256","collision_geometry_sha256"))
        assert retained_owner(exe,project,reviewed,root/doc["recipe"])==owner
        assert run(exe,"physical-owner",project,reviewed)==owner
        owner_negatives=[]
        for name,want in ((doc["recipe"],"V2 dependency digest mismatch"),
                (original_recipe["static_instances"][0]["asset_manifest"],"V2 dependency digest mismatch"),
                (original["fidelity"]["presets"][0]["path"],"Fidelity preset checksum mismatch")):
            p=root/name;raw=p.read_bytes();p.write_bytes(raw+b" ")
            try:run(exe,"physical-owner",project,reviewed,want)
            finally:p.write_bytes(raw)
            owner_negatives.append("changed consumed bytes "+name)
        missing=copy.deepcopy(doc);missing["dependency_sha256"].pop(doc["recipe"]);dump(project,missing)
        try:run(exe,"physical-owner",project,sha(project),"undeclared dependency")
        finally:dump(project,doc)
        owner_negatives.append("missing consumed dependency despite newly reviewed outer SHA")
        negatives=[]
        def invalid(label,mutate,want):
            x=copy.deepcopy(doc);mutate(x);dump(project,x)
            try:run(exe,"audit",project,sha(project),want)
            finally:dump(project,doc)
            negatives.append(label)
        invalid("ambiguous old placement",lambda x:x["character"].update(position_meters=[0,0,0]),"unsupported member")
        invalid("wrong world spawn",lambda x:x["character"]["placement"].update(world_spawn_meters=[0,0,0]),"separate world spawn mismatch")
        invalid("world spawn substituted for offset",lambda x:x["character"]["placement"].update(model_offset_meters=[2.65,-.1,0]),"model-local offset")
        invalid("arbitrary peer yaw",lambda x:x["additional_actors"][0].update(yaw_degrees=90),"unsupported member")
        invalid("wrong heading",lambda x:x["additional_actors"][0]["character"]["placement"].update(heading="authored-yaw"),"peer placement policy mismatch")
        invalid("duplicate ID",lambda x:x["additional_actors"][1].update(id="beta"),"duplicate actor ID")
        invalid("degenerate route",lambda x:x["additional_actors"][0]["character"]["placement"].update(goal_meters=[-8,0,-1.4]),"route horizontal endpoints too close")
        invalid("blocked route",lambda x:x["additional_actors"][0]["character"]["placement"].update(goal_meters=[500,0,500]),"signed scene Recast route refused")
        invalid("peer player speed",lambda x:x["additional_actors"][0]["character"]["locomotion"].update(player_speed_mps=1),"cannot own player speed")
        invalid("unsupported support",lambda x:x["character"]["locomotion"]["walk_support"]["left"].update(contact_pivot={}),"unsupported member")
        invalid("wrong sole",lambda x:x["additional_actors"][1].update(support_sole_material="NotSignedSole"),"cannot identify distinct signed heel/toe")
        invalid("wrong manifest digest",lambda x:x["character"].update(asset_manifest_sha256="0"*64),"V2 Character manifest checksum mismatch")
        invalid("wrong motion digest",lambda x:x["additional_actors"][1]["character"]["locomotion"]["move"].update(sha256="0"*64),"Character motion checksum mismatch")
        invalid("wrong material digest",lambda x:x["additional_actors"][0]["character"]["material_profile"].update(sha256="0"*64),"Character material profile checksum mismatch")
        invalid("missing Recipe closure",lambda x:x["dependency_sha256"].pop(x["recipe"]),"undeclared dependency")
        extra=root/"unused.json";dump(extra,{})
        invalid("extra closure",lambda x:x["dependency_sha256"].update({"unused.json":sha(extra)}),"unconsumed dependencies");extra.unlink()
        missing_static=original_recipe["static_instances"][0]["asset_manifest"]
        invalid("missing static manifest closure",lambda x:x["dependency_sha256"].pop(missing_static),"undeclared dependency")
        preset=original["fidelity"]["presets"][0]["path"]
        invalid("missing Fidelity closure",lambda x:x["dependency_sha256"].pop(preset),"undeclared dependency")
        # Actual original non-Jolt candidate must independently cold-load
        # in existing ordinary v1 parser, with one real non-Jolt contact.
        mat=root/c["material_profile"]["path"];mraw=mat.read_bytes();original_mat=read(mat)
        oldraw=old.read_bytes()
        for mode in ("non-jolt","none"):
            altered=copy.deepcopy(original_mat)
            slot=altered["materials"]["Fate_Original_Pleated_Skirt"]
            if mode=="none":slot.pop("garment_contact")
            else:
                g=slot["garment_contact"]
                for k in list(g):
                    if k.startswith("jolt_"):g.pop(k)
            dump(mat,altered);digest=sha(mat)
            legacy=copy.deepcopy(original);legacy["character"]["material_profile"]["sha256"]=digest;dump(old,legacy)
            modified=copy.deepcopy(doc);modified["dependency_sha256"][c["material_profile"]["path"]]=digest
            for actor in (modified["character"],*(a["character"] for a in modified["additional_actors"])):
                actor["material_profile"]["sha256"]=digest
            dump(project,modified)
            try:
                assert "Actual legacy garment inventory verified" in run(exe,"legacy-garment-review",old,mode)
                run(exe,"audit",project,sha(project),"requires exactly one supported signed Jolt garment stream")
            finally:mat.write_bytes(mraw);old.write_bytes(oldraw);dump(project,doc)
            negatives.append("legacy-valid "+mode+" garment refused")
        # Actual signed malformed garment material: valid exact link bytes
        # but wrong semantic collision source. The real original decoder,
        # not a missing field or unverified SHA, must reject it.
        altered=copy.deepcopy(original_mat)
        altered["materials"]["Fate_Original_Pleated_Skirt"]["garment_contact"]["body_slot"]="Fate_Original_Pleated_Skirt"
        dump(mat,altered);digest=sha(mat)
        modified=copy.deepcopy(doc);modified["dependency_sha256"][c["material_profile"]["path"]]=digest
        for actor in (modified["character"],*(a["character"] for a in modified["additional_actors"])):
            actor["material_profile"]["sha256"]=digest
        dump(project,modified)
        try:run(exe,"audit",project,sha(project),"Garment contact needs a textured masked Skin collision source")
        finally:mat.write_bytes(mraw);dump(project,doc)
        negatives.append("rehashed signed malformed garment collision source")
        # A separate actual selected basic Door manifest, exact reviewed
        # Recipe/lock closure. This is not Jolt collider/trigger execution.
        recipe,lock,raw_recipe,raw_lock,door,variant=stage_basic_door(repo,root,original,original_recipe,doc,project)
        try:
            with_door=run(exe,"audit",project,sha(project))
            owner_with_door=run(exe,"physical-owner",project,sha(project))
            assert owner_with_door["receipt"]==with_door and owner_with_door["render_admission_allowed"] is False
            assert owner_with_door["render_geometry_sha256"]==owner["render_geometry_sha256"]
            run(exe,"physical-owner",project,reviewed,"reviewed Project digest mismatch")
            owner_negatives.append("valid rehashed Door/Recipe/lock with stale reviewed outer SHA")
            assert len(with_door["bricks"])==1 and with_door["bricks"][0]["instance_id"]=="diagnostic-door"
            assert with_door["bricks"][0]["locked"] is True and with_door["render_capability_status"]=="blocked_unsupported"
            assert with_door["dependency_sha256"]==variant["dependency_sha256"] and with_door["jolt_executed"] is False
            doorraw=door.read_bytes();door.write_bytes(doorraw+b" ")
            try:
                run(exe,"audit",project,sha(project),"Brick manifest checksum mismatch")
                run(exe,"physical-owner",project,sha(project),"Brick manifest checksum mismatch")
                owner_negatives.append("changed selected Door manifest")
            finally:door.write_bytes(doorraw)
            negatives.append("actual selected Door manifest byte tamper")
        finally:recipe.write_bytes(raw_recipe);lock.write_bytes(raw_lock);door.unlink();(root/"door").rmdir();dump(project,doc)
        assert inventory(root)==baseline and run(exe,"audit",project,reviewed)==receipt
        try:stage.stage(root,project,exe,root/"absent-kernel",root/"forbidden-v2",verify=False)
        except ValueError as err:assert "Project v2 is review-only" in str(err)
        else:raise AssertionError("Physical v2 staging unexpectedly admitted")
        assert not (root/"forbidden-v2").exists()
        print(json.dumps({"test":"actual physical v2 signed closure audit (render blocked)","source_project_sha256":PIN,
            "copy_bytes":copied_bytes,"receipt":receipt,"real_selected_door_receipt":with_door,"negatives":negatives,
            "verified_owner":owner,"verified_owner_real_door":owner_with_door,"verified_owner_negatives":owner_negatives,
            "retained_owner_stale_source_refused":True,"relocated_distinct_owner_exact":True,
            "exact_cold":True,"source_unchanged":True,"jolt_executed":False,"render_executed":False},sort_keys=True))
    assert inventory(source.parent)==original_inventory
if __name__=="__main__":
    argv=sys.argv[1:]
    basic_door=argv[-1:]==["--basic-door-session"]
    bounded_shadow_viewport=argv[-1:]==["--bounded-physical-shadow-viewport"]
    bounded_tagged_shadow_2x=argv[-1:]==["--bounded-tagged-physical-shadow-2x-viewport"]
    bounded_tagged_shadow_viewport=bounded_tagged_shadow_2x or argv[-1:]==["--bounded-tagged-physical-shadow-viewport"]
    bounded_tagged_viewport=bounded_tagged_shadow_viewport or argv[-1:]==["--bounded-tagged-physical-viewport"]
    bounded_viewport=bounded_tagged_viewport or bounded_shadow_viewport or argv[-1:]==["--bounded-physical-viewport"]
    bounded_tagged_cpu=argv[-1:]==["--bounded-tagged-physical-session"]
    bounded_cpu=bounded_tagged_cpu or argv[-1:]==["--bounded-physical-session"]
    nearest_door=argv[-1:]==["--nearest-door-session"]
    package_causal=argv[-1:]==["--reviewed-package-causal"]
    player_package=package_causal or argv[-1:]==["--reviewed-package"]
    player_mask=argv[-1:]==["--interactive-player-exact-classic-mask-diagnostic"]
    player_causal=argv[-1:]==["--interactive-player-exact-classic-causal"]
    player_exact=player_causal or player_mask or argv[-1:]==["--interactive-player-exact-classic"]
    player_cast=player_exact or argv[-1:]==["--interactive-player-headless-2x-cast"]
    player_static=player_cast or argv[-1:]==["--interactive-player-headless-2x-static"]
    player_2x=player_static or argv[-1:]==["--interactive-player-headless-2x"]
    player_headless=player_2x or argv[-1:] in (["--player-headless"],["--interactive-player-headless"])
    player_window=argv[-1:] in (["--player-window"],["--interactive-player-window"])
    interactive_viewport=argv[-1:]==["--interactive-door-viewport"]
    interactive=nearest_door or player_package or player_causal or player_mask or interactive_viewport or argv[-1:] in (["--interactive-door-session"],["--interactive-player-window"],["--interactive-player-headless"],["--interactive-player-headless-2x"],["--interactive-player-headless-2x-static"],["--interactive-player-headless-2x-cast"],["--interactive-player-exact-classic"])
    bounded_tagged_player=argv[-1:]==["--bounded-player-headless-tagged-2x"]
    bounded_player_window=argv[-1:]==["--bounded-player-window"]
    bounded_player=bounded_player_window or argv[-1:]==["--bounded-player-headless"]
    bounded_editor_roster=argv[-1:]==["--bounded-editor-roster"]
    bounded_editor_roster_ui=argv[-1:]==["--bounded-editor-roster-ui"]
    session_only=bounded_tagged_player or bounded_editor_roster_ui or bounded_editor_roster or bounded_player or bounded_viewport or bounded_cpu or interactive or basic_door or player_window or player_headless or argv[-1:]==["--session-only"]
    if session_only:argv=argv[:-1]
    main(*(Path(arg).resolve() for arg in argv),session_only=session_only,basic_door=basic_door,interactive=interactive,interactive_viewport=interactive_viewport,player_window=player_window,player_headless=player_headless,player_2x=player_2x,player_static=player_static,player_cast=player_cast,player_exact=player_exact,player_mask=player_mask,player_package=player_package,player_causal=player_causal,package_causal=package_causal,nearest_door=nearest_door,bounded_cpu=bounded_cpu,bounded_viewport=bounded_viewport,bounded_shadow_viewport=bounded_shadow_viewport,bounded_tagged_cpu=bounded_tagged_cpu,bounded_tagged_viewport=bounded_tagged_viewport,bounded_player=bounded_player,bounded_player_window=bounded_player_window,bounded_tagged_shadow_viewport=bounded_tagged_shadow_viewport,bounded_editor_roster=bounded_editor_roster,bounded_editor_roster_ui=bounded_editor_roster_ui,bounded_tagged_shadow_2x=bounded_tagged_shadow_2x,bounded_tagged_player=bounded_tagged_player)
