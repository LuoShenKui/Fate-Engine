#!/usr/bin/env python3
"""Actual saved V1 editor transaction -> V2 candidate; independent test reviewer."""
import copy
import importlib.util
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from native_project_v2_physical_fixture import PIN, sha, read, dump, inventory

def main(repo, exe, source, ui_exe=None, edit_only=False, edit_ui_exe=None, preview_exe=None, gpu_preview=False):
    assert sha(source) == PIN
    original_inventory = inventory(source.parent)
    stage_spec = importlib.util.spec_from_file_location("native_stage", repo/"native/stage_native_project.py")
    stage = importlib.util.module_from_spec(stage_spec)
    stage_spec.loader.exec_module(stage)
    collector = stage.Closure(source.parent, owner_internal_original=True)
    entry = collector.collect(source)
    deps = {k.as_posix():v for k,v in collector.inputs.items() if k != entry}
    original = read(source)
    recipe = read(source.parent/original["recipe"])
    with tempfile.TemporaryDirectory(prefix="fate-native-bounded-draft-") as directory:
        parent = Path(directory).resolve()
        root = parent/"saved-v1"
        for name, expected in collector.inputs.items():
            out = root/name
            out.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(source.parent/name, out)
            assert sha(out) == expected
        opened = root/entry
        # Arbitrary neighbor isn't an input and must not leak into a draft.
        (root/"unconsumed-sentinel.txt").write_text("not a dependency")
        before = inventory(root)
        def run(*args):
            r = subprocess.run([str(exe), *map(str,args)], capture_output=True,text=True,timeout=150)
            assert r.returncode == 0,(r.returncode,r.stdout,r.stderr)
            return r.stdout.strip()
        dest = parent/"candidate"
        if edit_ui_exe:
            import json
            from bounded_tagged_fixture import stage_variants
            # Exact real create transaction first. Existing typed edit
            # control fixture already proves this generated candidate pin.
            run("create",opened,dest,4)
            generated=dest/"bounded.draft.project.json"
            assert sha(generated)=="665f8349e1eb21465a72ff71ad8045eb96cd651bbe4f7cbbc954a15f11b99119"
            generated_doc=read(generated)
            (dest/"draft-edit-disposable.txt").write_text("Fate bounded draft edit disposable clone")
            revision=parent/"candidate.revision"
            def stamps(path):
                return {p.relative_to(path):p.stat().st_mtime_ns for p in path.rglob("*") if p.is_file()}
            def ui(mode,*more):
                prior,prior_times=inventory(dest),stamps(dest);ordinary_times=stamps(root)
                result=subprocess.run([str(edit_ui_exe),str(opened),str(root/original["recipe"]),mode,
                                       str(generated),sha(generated),*more],capture_output=True,text=True,timeout=420)
                print(result.stdout+result.stderr,end="")
                assert result.returncode==0,result.returncode
                assert inventory(dest)==prior and stamps(dest)==prior_times and inventory(root)==before and stamps(root)==ordinary_times
                return result.stdout
            ui("--edit-negative")
            assert not revision.exists() and not (parent/"candidate.revision.fate-bounded-draft-pending").exists()
            # Same exact technical variant generation as actual typed edit
            # proof: alpha and beta own genuinely different marker GLBs.
            distinct=copy.deepcopy(generated_doc)
            _,variants=stage_variants(dest,distinct["character"],("alpha","beta"),sha,dump)
            for row in distinct["additional_actors"]:
                if row["id"] in variants:
                    binding,files=variants[row["id"]];row["character"].update(binding);distinct["dependency_sha256"].update(files)
            dump(generated,distinct)
            (dest/"unconsumed-neighbor.txt").write_text("never copy this")
            alpha=next(r["character"] for r in distinct["additional_actors"] if r["id"]=="alpha")
            alpha_manifest=read(dest/alpha["asset_manifest"])
            output=ui("--edit-distinct",alpha["asset_manifest_sha256"],alpha_manifest["runtime"]["sha256"],alpha["material_profile"]["sha256"])
            receipts=[line.split() for line in output.splitlines() if line.startswith("DRAFT_EDIT_UI_CANDIDATE ")]
            assert len(receipts)==1
            _,n,candidate,source_sha,count=receipts[0];assert n=="4"
            path=revision/"bounded.draft.project.json";doc=read(path)
            expected={**deps,**variants["alpha"][1]}
            assert candidate==sha(path) and source_sha==sha(generated) and int(count)==len(expected)
            assert doc["dependency_sha256"]==expected and inventory(revision)=={**expected,path.name:candidate}
            assert not any(name in expected for name in variants["beta"][1])
            assert {k:v for k,v in doc.items() if k not in ("additional_actors","dependency_sha256")}=={k:v for k,v in distinct.items() if k not in ("additional_actors","dependency_sha256")}
            assert [r["id"] for r in doc["additional_actors"]]==["route-beta","gamma","delta"]
            wanted={"route-beta":("alpha",[-8,-.1,-1.4],[-10.6,-.1,-1.4]),
                    "gamma":("gamma",[7,-.1,-1.4],[7,-.1,1.2]),"delta":("primary",[-4,-.1,1.4],[-6.6,-.1,1.4])}
            for row in doc["additional_actors"]:
                template,start,goal=wanted[row["id"]]
                source_actor=distinct["character"] if template=="primary" else next(r["character"] for r in distinct["additional_actors"] if r["id"]==template)
                full=copy.deepcopy(source_actor);full["locomotion"].pop("player_speed_mps",None)
                placement=row["character"]["placement"];full["placement"]=placement
                assert row["character"]==full and row["support_sole_material"]=="Fate_BaseBody_Neutral"
                assert placement["kind"]=="routed" and placement["heading"]=="route-derived"
                assert all(abs(a-b)<1e-6 for a,b in zip(placement["start_meters"],start,strict=True))
                assert all(abs(a-b)<1e-6 for a,b in zip(placement["goal_meters"],goal,strict=True))
            # Separate actual reviewer computes digest itself. It is not
            # called by the editor or its GUI transaction.
            audited=json.loads(run("review",path,sha(path),4))
            assert audited["dependency_sha256"]==expected and audited["closure_verified"] and not audited["production_admitted"]
            assert set(audited["actors"])=={"primary","route-beta","gamma","delta"}
            assert inventory(revision)=={**expected,path.name:candidate} and inventory(root)==before and inventory(source.parent)==original_inventory
            print("Actual editor Edit unreviewed draft, exact source fields/Save As and pruned distinct template closure; independent reviewer, no launch")
            return
        if preview_exe:
            # Actual creation then editing using separate authoring process;
            # explicit local preview never uses test-reviewed owner/digest.
            run("create",opened,dest,4)
            candidate=dest/"bounded.draft.project.json"
            generated=inventory(dest);edited=parent/"edited"
            for n in range(1,5):
                run("edit",candidate,edited,n)
                path=edited/"bounded.draft.project.json";before_preview=inventory(edited)
                result=subprocess.run([str(preview_exe),str(path),str(n)],capture_output=True,text=True,timeout=300 if gpu_preview else 150)
                print(result.stdout+result.stderr,end="")
                expected=f"LocalDraftViewportActual count={n},directed_peer_pairs={n*(n-1)},reviewed=false,production=false,window=false" if gpu_preview else f"LocalDraftPreviewActual count={n},ticks=96,cloth_steps=192,reviewed=false,render=false,production=false"
                assert result.returncode==0 and expected in result.stdout
                assert inventory(edited)==before_preview and inventory(dest)==generated and inventory(root)==before
                if n==4:
                    import os,queue,threading
                    # Owned fresh candidate only, exact unchanged original
                    # Recipe. No mutation to symlink/hardlink/replacement.
                    assert parent.parent==Path(tempfile.gettempdir()).resolve() and parent.name.startswith("fate-native-bounded-draft-")
                    assert edited==parent/"edited" and edited.resolve(strict=True)==edited and not edited.is_symlink()
                    assert path==edited/"bounded.draft.project.json" and path.resolve(strict=True)==path and path.is_file() and path.stat().st_nlink==1
                    dep=edited/read(path)["recipe"]
                    assert dep==edited/"n129-selected-upper-front34.recipe.json"
                    def regular():
                        return dep.is_file() and not dep.is_symlink() and dep.resolve(strict=True)==dep and dep.stat().st_nlink==1 and dep.stat().st_size==5391
                    assert regular() and sha(dep)=="793d58c88d251579081b24e7e5e4e7166a4a7b8e0ef1e0ccb27fbec48f36a027"
                    stamp=dep.stat();raw=dep.read_bytes();changed=raw.replace(b" ",b"\t",1)
                    assert changed!=raw and len(changed)==len(raw)
                    mtimes={p.relative_to(edited):p.stat().st_mtime_ns for p in edited.rglob("*") if p.is_file()}
                    mutated=False
                    proc=subprocess.Popen([str(preview_exe),str(path),str(n),"--stale"],stdin=subprocess.PIPE,stdout=subprocess.PIPE,stderr=subprocess.PIPE,text=True)
                    try:
                        q=queue.Queue(maxsize=1);reader=threading.Thread(target=lambda:q.put(proc.stdout.readline()),daemon=True);reader.start()
                        assert q.get(timeout=90).strip()=="LocalDraftPreviewStaleReady";reader.join()
                        assert regular() and dep.read_bytes()==raw and (dep.stat().st_dev,dep.stat().st_ino)==(stamp.st_dev,stamp.st_ino)
                        mutated=True;dep.write_bytes(changed)
                        out,err=proc.communicate("mutated\n",timeout=90)
                        assert proc.returncode==0 and "LocalDraftPreviewStaleRefused" in out,(out,err)
                    finally:
                        if proc.poll() is None:proc.kill();proc.communicate()
                        if mutated:
                            assert regular() and (dep.stat().st_dev,dep.stat().st_ino)==(stamp.st_dev,stamp.st_ino) and dep.read_bytes()==changed,"Unexpected stale challenge replacement; do not overwrite"
                            dep.write_bytes(raw);os.utime(dep,ns=(stamp.st_atime_ns,stamp.st_mtime_ns),follow_symlinks=False)
                    assert inventory(edited)==before_preview
                    assert mtimes=={p.relative_to(edited):p.stat().st_mtime_ns for p in edited.rglob("*") if p.is_file()}
                shutil.rmtree(edited)
            assert inventory(source.parent)==original_inventory
            return
        if edit_only:
            import json
            from bounded_tagged_fixture import stage_variants
            # Real create API first; then exact source templates derived by
            # previously actual-tested private technical fixture generator.
            run("create",opened,dest,4)
            generated=dest/"bounded.draft.project.json"
            generated_doc=read(generated)
            (dest/"draft-edit-disposable.txt").write_text("Fate bounded draft edit disposable clone")
            generated_before=inventory(dest)
            edited=parent/"edited"
            # Direct mutation mode must fail for a linked Recipe or wrong
            # sentinel before creating a destination or changing any byte.
            def guard_refuses():
                prior=inventory(dest)
                result=subprocess.run([str(exe),"edit-negatives",str(generated),str(edited)],capture_output=True,text=True,timeout=150)
                assert result.returncode!=0 and "exact pinned generated candidate" in result.stderr,result.stderr
                assert inventory(dest)==prior and not edited.exists()
            sentinel=dest/"draft-edit-disposable.txt";sentinel.write_text("wrong disposable sentinel")
            guard_refuses();sentinel.write_text("Fate bounded draft edit disposable clone")
            linked=parent/"draft-recipe-hardlink";linked.hardlink_to(dest/generated_doc["recipe"])
            try:guard_refuses()
            finally:linked.unlink()
            stamps={p.relative_to(dest):p.stat().st_mtime_ns for p in dest.rglob("*") if p.is_file()}
            run("edit-negatives",generated,edited)
            assert inventory(dest)==generated_before and not edited.exists()
            assert stamps=={p.relative_to(dest):p.stat().st_mtime_ns for p in dest.rglob("*") if p.is_file()}
            for n in range(1,5):
                candidate,source_sha,count=run("edit",generated,edited,n).split()
                path=edited/"bounded.draft.project.json";doc=read(path)
                assert candidate==sha(path) and source_sha==sha(generated) and int(count)==len(deps)
                assert inventory(edited)=={**deps,path.name:candidate}
                assert {k:v for k,v in doc.items() if k!="additional_actors"}=={k:v for k,v in generated_doc.items() if k!="additional_actors"}
                assert [r["id"] for r in doc["additional_actors"]]==list(reversed(["route-beta","route-alpha","route-gamma"][:n-1]))
                audited=json.loads(run("review",path,sha(path),n))
                assert not audited["production_admitted"] and audited["closure_verified"]
                assert inventory(dest)==generated_before
                shutil.rmtree(edited)
            # Distinct actual source templates, not dummy alternate name.
            # Original remains primary and gamma; only alpha/beta use separately
            # validated marker GLBs, so removing either must prune exactly its
            # three consumed manifest/material/runtime files.
            distinct=copy.deepcopy(generated_doc)
            _,variants=stage_variants(dest,distinct["character"],("alpha","beta"),sha,dump)
            for row in distinct["additional_actors"]:
                if row["id"] in variants:
                    binding,files=variants[row["id"]];row["character"].update(binding);distinct["dependency_sha256"].update(files)
            dump(generated,distinct)
            (dest/"unconsumed-neighbor.txt").write_text("never copy this")
            original_distinct=inventory(dest)
            for n in range(1,5):
                candidate,source_sha,count=run("edit",generated,edited,n).split()
                path=edited/"bounded.draft.project.json";doc=read(path)
                expected=deps.copy()
                if n>=2:expected.update(variants["alpha"][1])
                if n>=3:expected.update(variants["beta"][1])
                assert candidate==sha(path) and source_sha==sha(generated) and int(count)==len(expected)
                assert inventory(edited)=={**expected,path.name:candidate} and doc["dependency_sha256"]==expected
                wanted={"route-beta":"alpha","route-alpha":"beta","route-gamma":"primary"}
                for row in doc["additional_actors"]:
                    template=wanted[row["id"]]
                    source_actor=distinct["character"] if template=="primary" else next(a["character"] for a in distinct["additional_actors"] if a["id"]==template)
                    full=copy.deepcopy(source_actor);full["locomotion"].pop("player_speed_mps",None);full["placement"]=row["character"]["placement"]
                    assert row["character"]==full
                audited=json.loads(run("review",path,sha(path),n))
                assert set(audited["actors"])=={"primary",*(row["id"] for row in doc["additional_actors"])}
                assert audited["dependency_sha256"]==expected and not audited["production_admitted"]
                assert inventory(dest)==original_distinct
                shutil.rmtree(edited)
            # Strict source opening rejects unconsumed metadata rather than
            # using the proposal-only pruning gate as an approval shortcut.
            trial=copy.deepcopy(distinct);trial["dependency_sha256"]["unconsumed-neighbor.txt"]=sha(dest/"unconsumed-neighbor.txt")
            dump(generated,trial);changed=inventory(dest)
            run("edit-refuse-open",generated,edited,"unconsumed dependencies")
            assert inventory(dest)==changed and not edited.exists()
            dump(generated,distinct)
            trial=copy.deepcopy(distinct);trial["profile"]="humanoid-routed-physical";trial["additional_actors"]=trial["additional_actors"][:2]
            dump(generated,trial);changed=inventory(dest)
            run("edit-refuse-open",generated,edited,"requires humanoid-routed-physical-cpu-bounded")
            assert inventory(dest)==changed and not edited.exists()
            assert inventory(root)==before and inventory(source.parent)==original_inventory
            print("Actual unreviewed draft reopen/edit 1–4, exact distinct templates and dependency pruning; separate external test review, no production admission")
            return
        ui_receipts={}
        if ui_exe:
            mtimes={p.relative_to(root):p.stat().st_mtime_ns for p in root.rglob("*") if p.is_file()}
            # Standalone mutation guard must refuse before renderer init, even
            # if the alleged external Recipe contains the exact pinned bytes.
            recipe_path=root/original["recipe"]
            def refused(test_recipe):
                prior=inventory(root)
                r=subprocess.run([str(ui_exe),str(opened),str(test_recipe),"--create"],capture_output=True,text=True,timeout=20)
                assert r.returncode==3 and "exact pinned source, Recipe and disposable sentinel" in r.stderr,r.stderr
                assert inventory(root)==prior
            wrong=parent/"wrong-recipe.json";shutil.copyfile(recipe_path,wrong)
            wrong_bytes=wrong.read_bytes();refused(wrong);assert wrong.read_bytes()==wrong_bytes;wrong.unlink()
            hard=parent/"recipe-hardlink";hard.hardlink_to(recipe_path)
            try:refused(recipe_path)
            finally:hard.unlink()
            backup=parent/"recipe-backup";recipe_path.rename(backup);recipe_path.symlink_to(backup)
            try:refused(recipe_path)
            finally:recipe_path.unlink();backup.rename(recipe_path)
            assert inventory(root)==before and mtimes=={p.relative_to(root):p.stat().st_mtime_ns for p in root.rglob("*") if p.is_file()}
            result=subprocess.run([str(ui_exe),str(opened),str(root/original["recipe"]),"--create"],
                                  capture_output=True,text=True,timeout=420)
            print(result.stdout+result.stderr,end="")
            assert result.returncode==0,result.returncode
            for line in result.stdout.splitlines():
                if line.startswith("DRAFT_UI_CANDIDATE "):
                    _,n,digest,source_sha,count=line.split();assert int(n) not in ui_receipts;ui_receipts[int(n)]=(digest,source_sha,count)
            assert set(ui_receipts)=={1,4}
            assert inventory(root)==before and mtimes=={p.relative_to(root):p.stat().st_mtime_ns for p in root.rglob("*") if p.is_file()}
        else:
            assert run("negatives",opened,dest)
            assert inventory(root) == before and not dest.exists()
        for n in ((1,4) if ui_exe else range(1,5)):
            if ui_exe:
                dest=parent/("saved-v1.bounded-draft" if n==1 else "candidate-four")
                candidate,source_sha,count=ui_receipts[n]
            else:
                candidate, source_sha, count = run("create",opened,dest,n).split()
            path = dest/"bounded.draft.project.json"
            # Candidate identity is not review. This separate test process
            # independently reads the authored bytes and explicitly authorizes them.
            independently_reviewed = sha(path)
            assert independently_reviewed == candidate and source_sha == PIN and int(count) == len(deps)
            assert inventory(dest) == {**deps,path.name:independently_reviewed}
            doc = read(path)
            assert doc["profile"] == "humanoid-routed-physical-cpu-bounded" and doc["version"] == 2
            assert {k:doc[k] for k in ("recipe","brick_lockfile","asset_manifest","fidelity")} == {k:original[k] for k in ("recipe","brick_lockfile","asset_manifest","fidelity")}
            primary = copy.deepcopy(original["character"])
            offset = primary.pop("position_meters")
            assert primary.pop("binding") == "player"
            primary["asset_manifest_sha256"] = deps[primary["asset_manifest"]]
            primary["placement"] = {"kind":"player","world_spawn_meters":recipe["player_spawn_meters"],"model_offset_meters":offset,"heading":"recipe-spawn-facing"}
            assert doc["character"] == primary and doc["dependency_sha256"] == deps
            assert [r["id"] for r in doc["additional_actors"]] == ["beta","alpha","gamma"][:n-1]
            placements = {"beta":([-8,-.1,-1.4],[-10.8,-.1,-1.4]),"alpha":([-4,-.1,1.4],[-6.8,-.1,1.4]),"gamma":([7,-.1,-1.4],[7,-.1,1.2])}
            for row in doc["additional_actors"]:
                peer = copy.deepcopy(primary)
                peer["locomotion"].pop("player_speed_mps")
                peer["placement"] = row["character"]["placement"]
                start, goal = placements[row["id"]]
                assert peer["placement"]["kind"] == "routed" and peer["placement"]["heading"] == "route-derived"
                assert all(abs(a-b)<1e-6 for a,b in zip(peer["placement"]["start_meters"],start,strict=True))
                assert all(abs(a-b)<1e-6 for a,b in zip(peer["placement"]["goal_meters"],goal,strict=True))
                assert row["character"] == peer and row["support_sole_material"] == "Fate_BaseBody_Neutral"
            import json
            audited = json.loads(run("review",path,independently_reviewed,n))
            assert audited["dependency_sha256"] == deps and audited["closure_verified"] and audited["recast_route_checked"]
            assert not audited["jolt_executed"] and not audited["render_executed"] and not audited["production_admitted"]
            assert set(audited["actors"]) == {"primary",*["beta","alpha","gamma"][:n-1]}
            assert inventory(root) == before and inventory(dest) == {**deps,path.name:independently_reviewed}
            if n == 4:
                # Independent reviewed opener must fail after a same-size dependency drift.
                dep = dest/doc["recipe"]
                original_bytes = dep.read_bytes(); changed_bytes = original_bytes.replace(b" ",b"\t",1)
                assert changed_bytes != original_bytes and len(changed_bytes) == len(original_bytes)
                dep.write_bytes(changed_bytes)
                rejected = subprocess.run([str(exe),"review",str(path),independently_reviewed,str(n)],capture_output=True,text=True,timeout=150)
                assert rejected.returncode != 0 and "dependency digest mismatch" in rejected.stderr,rejected.stderr
                dep.write_bytes(original_bytes)
                assert inventory(dest) == {**deps,path.name:independently_reviewed}
            shutil.rmtree(dest)
        if ui_exe:
            assert inventory(root)==before and inventory(source.parent)==original_inventory
            print("Actual UI candidate path/fingerprint/closure and independent reviewed decoder exact; separate source unchanged.")
            return
        # Actual permissive V1 parser may accept unknown/duplicate source
        # metadata; the conversion must not silently drop or reinterpret it.
        trial = copy.deepcopy(original);trial["future_draft_feature"] = True
        dump(opened,trial);changed = inventory(root)
        assert run("unsupported",opened,dest) == ""
        assert inventory(root) == changed and not dest.exists()
        raw = source.read_text(encoding="utf-8")
        opened.write_text(raw.replace('"version": 1,','"version": 1, "version": 1,',1))
        changed = inventory(root)
        assert run("duplicate-json",opened,dest) == ""
        assert inventory(root) == changed and not dest.exists()
        assert inventory(source.parent) == original_inventory
    print("Actual clean V1 -> bounded unreviewed draft counts1–4, separate exact reviewed decoder, source/closure preserved; no runtime/production admission")

if __name__ == "__main__":
    args=sys.argv[1:]
    assert len(args)==3 or (len(args)==4 and args[3]=="--edit") or (len(args)==5 and args[3] in ("--ui","--edit-ui","--preview","--gpu-preview"))
    main(*(Path(a).resolve() for a in args[:3]),ui_exe=Path(args[4]).resolve() if len(args)==5 and args[3]=="--ui" else None,edit_only=len(args)==4,edit_ui_exe=Path(args[4]).resolve() if len(args)==5 and args[3]=="--edit-ui" else None,preview_exe=Path(args[4]).resolve() if len(args)==5 and args[3] in ("--preview","--gpu-preview") else None,gpu_preview=len(args)==5 and args[3]=="--gpu-preview")
