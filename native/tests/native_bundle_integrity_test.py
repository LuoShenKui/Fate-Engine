"""Check the actual relocated runtime, then exercise reversible bundle faults."""
import hashlib
import json
import os
from pathlib import Path
import resource
import signal
import subprocess
import sys


def raw_sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read_json(path):
    return json.loads(path.read_bytes())


def dump(path,document):
    path.write_text(json.dumps(document,indent=2)+"\n",encoding="utf-8")


def run(args, failure=None, env=None):
    result=subprocess.run([str(a) for a in args],capture_output=True,text=True,timeout=55,env=env)
    if failure is None:
        assert result.returncode==0,result.stdout+result.stderr
    else:
        assert result.returncode!=0 and failure in result.stderr,result.stdout+result.stderr
    return result.stdout


def main():
    source,root,project,runtime,kernel=map(Path,sys.argv[1:6])
    bundle=root/"integrity-bundle"
    run([sys.executable,source/"native/stage_native_project.py","--root",root,"--project",project,
         "--runtime",runtime,"--kernel",kernel,"--output",bundle,"--verify"])
    native=bundle/"bin/fate_native_room"
    manifest=bundle/"bundle.json"
    fresh=manifest.read_bytes()
    original=read_json(manifest)
    inside=bundle/original["project"]
    authored=read_json(inside)
    motion=inside.parent/authored["character"]["motion"]["path"]
    rel_motion=motion.relative_to(bundle).as_posix()
    material=inside.parent/authored["character"]["material_profile"]["path"]
    asset_manifest=inside.parent/authored["character"]["asset_manifest"]
    actor=asset_manifest.parent/read_json(asset_manifest)["runtime"]["entry"]
    assert {rel_motion,material.relative_to(bundle).as_posix(),actor.relative_to(bundle).as_posix()}<={
        item["path"] for item in original["files"]}
    assert f"verified {len(original['files'])} file hashes" in run([native,"--check-bundle"])

    motion_bytes=motion.read_bytes()
    motion.unlink()
    run([native,"--check-bundle"],f"missing or non-regular bundle file (links not allowed): {rel_motion}")
    motion.write_bytes(motion_bytes+b" ")
    run([native,"--smoke-bundle-headless"],f"bundle checksum mismatch: {rel_motion}")
    motion.write_bytes(motion_bytes)

    def reject_manifest(edit,diagnostic):
        data=json.loads(fresh)
        edit(data)
        dump(manifest,data)
        try:
            run([native,"--check-bundle"],diagnostic)
        finally:
            manifest.write_bytes(fresh)

    reject_manifest(lambda data:data["files"].append(data["files"][0]),"duplicate bundle entry")
    reject_manifest(lambda data:data["files"].append({"path":"project/../outside.txt","sha256":"0"*64}),
                    "invalid file entry in bundle.json")
    reject_manifest(lambda data:data.update(files=[i for i in data["files"] if i["path"]!=rel_motion]),
                    f"project dependency is not listed in bundle.json: {rel_motion}")
    scratch=inside.parent/"unused-qa.txt"
    scratch.write_text("a listed but unreferenced project file",encoding="utf-8")
    reject_manifest(lambda data:data["files"].append({"path":scratch.relative_to(bundle).as_posix(),
                    "sha256":raw_sha(scratch)}),"unused project dependency listed")
    # An unlisted QA note is harmless; the declared render closure is exact.
    run([native,"--check-bundle"])
    original_copy=motion.with_suffix(".orig")
    motion.replace(original_copy)
    motion.symlink_to(original_copy.name)
    run([native,"--check-bundle"],"links not allowed")
    motion.unlink()
    original_copy.replace(motion)

    manifest.unlink()
    run([native,"--check-bundle"],"bundle.json")
    run([native],"bundle.json")
    manifest.write_bytes(fresh)

    reports=root/"bundle-receipts"
    reports.mkdir()
    def receipt(mode,name,expected,failure=None,env=None):
        path=reports/(name+".json")
        log=run([native,mode,"--receipt",path],failure,env)
        data=read_json(path)
        assert data["format"]==1 and data["mode"]==mode
        assert data["result"]==("failed" if failure else "passed")
        assert data["stages"]==dict(zip(("file_integrity","offscreen_graphics_smoke",
            "project_closure","world_kernel"),expected,strict=True)),data
        assert data["art_acceptance"]=="not_run" and data["build_verification"]=="not_run"
        assert data["graphics"]["desktop_swapchain_tested"] is False
        if failure:
            assert data["diagnostic"],data
        elif name=="world":
            assert data["diagnostic"] is None and data["graphics"]["backend"] is None
            assert data["graphics"]["submitted_frames"] is None
        return data,log

    check="--check-bundle"
    smoke="--smoke-bundle-headless"
    # nlohmann JSON writes sorted keys: file integrity, graphics, project, world.
    ok,skip,bad="passed","not_run","failed"
    world,log=receipt(check,"world",[ok,skip,ok,ok])
    assert "exact project dependency closure" in log
    assert world["manifest_sha256"]==raw_sha(manifest) and world["verified_file_count"]==len(original["files"])
    assert world["recipe_id"] and world["asset_id"]
    duplicate,_=receipt(check,"world-repeat",[ok,skip,ok,ok])
    assert duplicate==world
    world_path=reports/"world.json"
    saved=world_path.read_bytes()
    run([native,check,"--receipt",world_path],"existing paths are not overwritten")
    assert world_path.read_bytes()==saved
    def limit_receipt_write():
        signal.signal(signal.SIGXFSZ,signal.SIG_IGN)
        resource.setrlimit(resource.RLIMIT_FSIZE,(64,64))

    partial=reports/"partial.json"
    limited=subprocess.run([str(native),check,"--receipt",str(partial)],capture_output=True,
                           text=True,timeout=55,preexec_fn=limit_receipt_write)
    assert limited.returncode!=0 and "Could not write complete bundle receipt" in limited.stderr,limited
    assert partial.stat().st_size<=64
    try:
        read_json(partial)
    except json.JSONDecodeError:
        pass
    else:
        raise AssertionError("a failed write must not leave valid acceptance evidence")
    link=reports/"link.json"
    link.symlink_to("does-not-exist.json")
    run([native,check,"--receipt",link],"existing paths are not overwritten")
    assert not link.exists() and link.is_symlink()
    run([native,check,"--receipt",reports/"missing"/"out.json"],"cannot create new receipt")

    motion.write_bytes(motion_bytes+b" ")
    failure,_=receipt(check,"bad-hash",[bad,skip,skip,skip],f"bundle checksum mismatch: {rel_motion}")
    assert failure["manifest_sha256"]==world["manifest_sha256"] and failure["verified_file_count"] is None
    motion.write_bytes(motion_bytes)
    without_motion=json.loads(fresh)
    without_motion["files"]=[i for i in without_motion["files"] if i["path"]!=rel_motion]
    dump(manifest,without_motion)
    failure,_=receipt(check,"bad-closure",[ok,skip,bad,skip],"project dependency is not listed")
    assert failure["manifest_sha256"]==raw_sha(manifest)!=world["manifest_sha256"]
    manifest.write_bytes(fresh)

    bin_kernel=bundle/"bin/fate_world_kernel"
    good_kernel=bin_kernel.with_suffix(".saved")
    bin_kernel.replace(good_kernel)
    bin_kernel.write_text("#!/bin/sh\nexit 1\n",encoding="utf-8")
    bin_kernel.chmod(0o755)
    broken_kernel=json.loads(fresh)
    next(i for i in broken_kernel["files"] if i["path"]=="bin/fate_world_kernel")["sha256"]=raw_sha(bin_kernel)
    dump(manifest,broken_kernel)
    try:
        failure,_=receipt(check,"bad-world",[ok,skip,ok,bad],"World Kernel")
        assert failure["recipe_id"]==world["recipe_id"]
    finally:
        good_kernel.replace(bin_kernel)
        manifest.write_bytes(fresh)

    no_icd=str(reports/"missing-icd.json")
    broken_env=dict(os.environ,VK_DRIVER_FILES=no_icd,VK_ICD_FILENAMES=no_icd)
    failure,_=receipt(smoke,"bad-graphics",[ok,bad,ok,ok],"requested renderer",broken_env)
    assert failure["graphics"]["backend"] is None and failure["graphics"]["submitted_frames"] is None
    rendered,log=receipt(smoke,"offscreen",[ok,ok,ok,ok])
    assert rendered["manifest_sha256"]==world["manifest_sha256"] and rendered["recipe_id"]==world["recipe_id"]
    assert rendered["graphics"]=={"backend":"Vulkan","submitted_frames":132,"desktop_swapchain_tested":False}
    assert "GPU smoke test submitted 132 frames" in log
    print("Receipt v1: reproducible world-only and offscreen results; hash, closure, kernel and Vulkan faults separated; no overwrites.")

    final=run([native,"--smoke-bundle-headless"])
    assert "exact project dependency closure" in final and "GPU smoke test submitted 132 frames" in final
    scene_check=run([native,"--check-project",inside])
    assert "loaded asset" in scene_check and "file hashes" not in scene_check
    picks=bundle/"proof-motion-png"
    run([native,"--capture-look-motion",inside,picks])
    review=read_json(picks/"look-review.json")
    assert len(review["images"])==18 and review["pose"]["motion_sha256"]==raw_sha(motion)
    assert review["material_sha256"]==raw_sha(material) and review["character_sha256"]==raw_sha(actor)
    print(f"Portable self-check: {len(original['files'])} exact files; rejected missing, modified, duplicated, "
          f"out-of-root, unlisted, unused and linked entries. Restored bundle passed 132 frames and 18 signed looks.")


if __name__=="__main__":
    main()
