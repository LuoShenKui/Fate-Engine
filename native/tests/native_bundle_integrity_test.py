"""Check the actual relocated runtime, then exercise reversible bundle faults."""
import hashlib
import json
from pathlib import Path
import subprocess
import sys


def raw_sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read_json(path):
    return json.loads(path.read_bytes())


def dump(path,document):
    path.write_text(json.dumps(document,indent=2)+"\n",encoding="utf-8")


def run(args, failure=None):
    result=subprocess.run([str(a) for a in args],capture_output=True,text=True,timeout=55)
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
