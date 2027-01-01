"""Called by existing exact signed B4 fixture; actual native Player, CPU or explicit exact causal graphics."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tempfile
import sys

def check(repo,exe,project,reviewed,causal=False):
    loader=importlib.util.spec_from_file_location("private_review_stage",repo/"native/stage_reviewed_package.py")
    stage=importlib.util.module_from_spec(loader);loader.loader.exec_module(stage)
    legacy_loader=importlib.util.spec_from_file_location("existing_native_stage",repo/"native/stage_native_project.py")
    legacy=importlib.util.module_from_spec(legacy_loader);legacy_loader.loader.exec_module(legacy)
    try:legacy.Closure(project.parent,owner_internal_original=True).collect(project)
    except ValueError as e:assert "review-only" in str(e)
    else:raise AssertionError("normal staging accepted reviewed V2")
    sha=lambda x:hashlib.sha256(x).hexdigest()
    def file_sha(p):
        with p.open("rb") as f:return hashlib.file_digest(f,"sha256").hexdigest()
    kernel=exe.parent/"fate_world_kernel"
    env=os.environ.copy()
    for key in ("DISPLAY","WAYLAND_DISPLAY","SDL_VIDEODRIVER"):env.pop(key,None)
    with tempfile.TemporaryDirectory(prefix="fate-reviewed-package-") as d:
        work=Path(d).resolve();package=work/"package";unrelated=work/"cwd";unrelated.mkdir()
        source=project.parent;hidden=source.with_name(source.name+"-hidden")
        args=(project,reviewed,exe,file_sha(exe),kernel,file_sha(kernel),package)
        for bad in ((False,reviewed),(True,"0"*64)):
            try:stage.stage(project,bad[1],*args[2:],owner_internal_original=bad[0])
            except ValueError:pass
            else:raise AssertionError("stage wrong authority accepted")
            assert not package.exists()
        source_link=work/"source-project-link";os.link(project,source_link)
        try:
            try:stage.stage(*args,owner_internal_original=True)
            except ValueError as e:assert "ordinary canonical source file required" in str(e)
            else:raise AssertionError("stage accepted linked source")
            assert not package.exists()
        finally:source_link.unlink()
        manifest_sha=stage.stage(*args,owner_internal_original=True)
        assert package.stat().st_mode&0o777==0o700
        relocated=work/"relocated";package.rename(relocated);package=relocated
        assert not hidden.exists();source.rename(hidden)
        try:
            assert not project.exists()
            player=package/"bin/fate_native_player";marker=package/"reviewed-package.json";raw=marker.read_bytes()
            doc=json.loads(raw)
            def inventory():
                return {p.relative_to(package).as_posix():file_sha(p) for p in package.rglob("*") if p.is_file()}
            baseline=inventory()
            stage.verify_private_tree(package,doc["files"],manifest_sha)
            if causal:
                mode="--smoke-reviewed-package-exact-classic-causal"
                def graphics(ms=manifest_sha,ps=reviewed,want=None):
                    r=subprocess.run([str(player),mode,ms,ps],cwd=unrelated,env=env,capture_output=True,text=True,timeout=1000)
                    if want:
                        assert r.returncode!=0 and want in r.stdout+r.stderr and "ReviewedPlayerOffscreen tick=" not in r.stdout and "Reviewed Player source " not in r.stdout,(want,r.returncode,r.stdout,r.stderr)
                        assert "ReviewedClassicCausalReceipt " not in r.stdout and "ReviewedPackageCausalCompleted " not in r.stdout
                        return
                    print(r.stdout,end="");print(r.stderr,end="",file=sys.stderr)
                    assert r.returncode==0,(r.returncode,r.stderr)
                    def record(prefix):
                        lines=[line.removeprefix(prefix) for line in r.stdout.splitlines() if line.startswith(prefix)]
                        assert len(lines)==1
                        return json.loads(lines[0])
                    receipt=record("ReviewedClassicCausalReceipt ")
                    completed=record("ReviewedPackageCausalCompleted ")
                    assert receipt["kind"]=="fate.reviewed.classic.causal-correctness" and receipt["project_sha256"]==reviewed
                    assert receipt["strict_direct_visibility"] is False and receipt["causal_correctness"] is True and receipt["direct"]==14 and receipt["proved_static_masked"]==4
                    assert len(receipt["roles"])==18 and sum(row["state"]=="DirectVisible" for row in receipt["roles"])==14
                    assert {(row["frame"],row["role"]) for row in receipt["roles"] if row["state"]=="ProvedStaticMasked"}=={
                        ("sunset-backlight","beta"),("sunset-backlight","primary"),("extreme-dramatic","alpha"),("extreme-dramatic","primary")}
                    assert receipt["production_admitted"] is False and receipt["render_admitted"] is False
                    origin={"purpose":"private-owner-reviewed-v2-not-for-redistribution","manifest_sha256":manifest_sha,
                        "player_sha256":doc["files"]["bin/fate_native_player"],"kernel_sha256":doc["files"]["bin/fate_world_kernel"],
                        "files":len(doc["files"]),"consumed_project_files":len(doc["files"])-2}
                    assert receipt["package"]=={**origin,"closure_preflight_verified":True}
                    assert completed=={**origin,"kind":"fate.reviewed.package.causal-completed","project_sha256":reviewed,
                                       "package_bytes_unchanged":True,"production_admitted":False,"render_admitted":False}
                    assert r.stdout.count("ReviewedPlayer2xResolve tick=")==27 and r.stdout.count("ReviewedPlayerDoor tick=")==6
                    assert r.stdout.count("ReviewedPlayerMask restored ")==4 and r.stdout.count("ReviewedPlayerMask original replay exact ")==2
                    assert r.stdout.count("direct_all_roles=1")==2 and r.stdout.count("direct_all_roles=0")==2
                    return receipt
                graphics("0"*64,want="manifest digest mismatch")
                graphics(ps="0"*64,want="schema or reviewed Project mismatch")
                victim=package/doc["project"];original=victim.read_bytes()
                victim.write_bytes(original+b" ");graphics(want="file digest mismatch");victim.write_bytes(original)
                kernel_path=package/"bin/fate_world_kernel";moved=work/"kernel";kernel_path.rename(moved)
                kernel_path.write_bytes(b"corrupt kernel");graphics(want="file digest mismatch");kernel_path.unlink();moved.rename(kernel_path)
                # External pins may be recomputed on a modified descriptor,
                # but this is not the exact known causal source. Use a legal
                # change of JSON whitespace only, not a different scene.
                other=original+b" ";other_sha=sha(other);victim.write_bytes(other)
                fresh=json.loads(raw);fresh["project_sha256"]=other_sha;fresh["files"][doc["project"]]=other_sha
                altered=json.dumps(fresh).encode();marker.write_bytes(altered)
                graphics(sha(altered),ps=other_sha,want="requires exact known reviewed B4 source")
                victim.write_bytes(original);marker.write_bytes(raw)
                assert inventory()==baseline
                receipt=graphics()
                stage.verify_private_tree(package,doc["files"],manifest_sha);assert inventory()==baseline
                print(json.dumps({"private_reviewed_package_causal":True,"source_path_hidden":True,"manifest_sha256":manifest_sha,
                                  "strict_direct_visibility":False,"causal_correctness":True,"receipt":receipt,"production_admitted":False},sort_keys=True))
                return
            def run(ms=manifest_sha,ps=reviewed,want=None,mode="--check-reviewed-package"):
                cmd=[str(player),mode,ms,ps] if mode=="--check-reviewed-package" else [str(player),mode]
                r=subprocess.run(cmd,cwd=unrelated,env=env,capture_output=True,text=True,timeout=90)
                if want is None:
                    assert r.returncode==0,(r.returncode,r.stdout,r.stderr)
                    v=json.loads(r.stdout.splitlines()[-1]);assert v["kind"]=="fate.reviewed.package.cpu-check" and v["manifest_sha256"]==ms and v["project_sha256"]==ps and v["actual_tick"]==1 and v["actors"]==3 and v["production_admitted"] is False and v["render_executed"] is False
                    assert v["files"]==len(doc["files"]) and v["consumed_project_files"]==len(doc["files"])-2
                    return v
                assert r.returncode!=0 and want in r.stdout+r.stderr,(want,r.returncode,r.stdout,r.stderr)
            receipt=run();assert inventory()==baseline
            run("0"*64,want="manifest digest mismatch")
            run(ps="0"*64,want="schema or reviewed Project mismatch")
            run(want="Bundle integrity check failed",mode="--check-bundle")
            # Manifest corruption, even with independently recomputed test pin.
            for mutate,want in [
                (lambda x:x["files"].update({"../escape":"0"*64}),"invalid inventory member"),
                (lambda x:x["files"].update({"/absolute":"0"*64}),"invalid inventory member"),
                (lambda x:x["files"].pop("bin/fate_world_kernel"),"missing pinned Project or binary"),
            ]:
                fresh=json.loads(raw);mutate(fresh);altered=json.dumps(fresh).encode();marker.write_bytes(altered)
                run(sha(altered),want=want);marker.write_bytes(raw)
            duplicate=raw.replace(b'"version": 1',b'"version": 1, "version": 1');assert duplicate!=raw
            marker.write_bytes(duplicate);run(sha(duplicate),want="duplicate member");marker.write_bytes(raw)
            extra=package/"project/unconsumed.bin";extra.write_bytes(b"unconsumed")
            try:stage.verify_private_tree(package,doc["files"],manifest_sha)
            except ValueError as e:assert "extra file after check" in str(e)
            else:raise AssertionError("postcheck verifier allowed an extra file")
            run(want="extra or linked entry")
            fresh=json.loads(raw);fresh["files"]["project/unconsumed.bin"]=file_sha(extra)
            altered=json.dumps(fresh).encode();marker.write_bytes(altered)
            run(sha(altered),want="unconsumed or missing input");marker.write_bytes(raw);extra.unlink()
            extra_dir=package/"extra";extra_dir.mkdir();run(want="extra directory");extra_dir.rmdir()
            victim=package/doc["project"];original=victim.read_bytes()
            victim.write_bytes(original+b" ");run(want="file digest mismatch")
            try:stage.verify_private_tree(package,doc["files"],manifest_sha)
            except ValueError as e:assert "source digest mismatch" in str(e)
            else:raise AssertionError("postcheck verifier allowed changed payload")
            victim.write_bytes(original)
            marker.write_bytes(raw+b" ")
            try:stage.verify_private_tree(package,doc["files"],manifest_sha)
            except ValueError as e:assert "source digest mismatch" in str(e)
            else:raise AssertionError("postcheck verifier allowed changed marker")
            marker.write_bytes(raw)
            marker_link=work/"marker-link";os.link(marker,marker_link)
            run(want="nonregular or linked file");marker_link.unlink()
            # A fully rehashed package selecting another actual signed source
            # profile is still outside this exact original Classic CPU gate.
            different=json.loads(original)
            alternative=next(json.loads((package/"project"/r["path"]).read_bytes())["id"] for r in different["fidelity"]["presets"]
                             if json.loads((package/"project"/r["path"]).read_bytes())["id"]!="classic-cel")
            different["fidelity"]["default"]=alternative
            altered_project=json.dumps(different).encode();other_sha=sha(altered_project)
            victim.write_bytes(altered_project)
            other_manifest=json.loads(raw);other_manifest["project_sha256"]=other_sha;other_manifest["files"][doc["project"]]=other_sha
            altered_manifest=json.dumps(other_manifest).encode();marker.write_bytes(altered_manifest)
            run(sha(altered_manifest),ps=other_sha,want="requires exact selected original Classic 2x source")
            victim.write_bytes(original);marker.write_bytes(raw)
            dep=next(package/k for k in doc["files"] if k.startswith("project/") and k!=doc["project"])
            moved=work/"dependency";dep.rename(moved)
            run(want="missing entry");dep.symlink_to(moved);run(want="extra or linked entry")
            dep.unlink();os.link(moved,dep);run(want="extra or linked entry");dep.unlink();moved.rename(dep)
            binary=package/"bin/fate_world_kernel";old=work/"kernel";binary.rename(old)
            binary.write_bytes(b"corrupt kernel");run(want="file digest mismatch");binary.unlink();old.rename(binary)
            assert run()==receipt and inventory()==baseline
            print(json.dumps({"private_reviewed_package_cpu":True,"source_path_hidden":True,"manifest_sha256":manifest_sha,"receipt":receipt,"graphics":False,"production_admitted":False},sort_keys=True))
        finally: hidden.rename(source)
