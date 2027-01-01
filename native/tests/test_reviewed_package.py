"""Called by existing exact signed B4 fixture; actual native Player, no renderer."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import subprocess
import tempfile

def check(repo,exe,project,reviewed):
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
