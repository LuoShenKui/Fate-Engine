"""Prove the staged native project carries a secondary static mesh, not just the base."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

runtime, source = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
kernel = runtime.with_name("fate_world_kernel" + runtime.suffix)

def run(*args, cwd=None, ok=True):
    result = subprocess.run(args, cwd=cwd, text=True, capture_output=True, timeout=45)
    assert (result.returncode == 0) == ok, result.stdout + result.stderr
    return result.stdout + result.stderr

with tempfile.TemporaryDirectory(prefix="fate-static-placement-bundle-") as tmp:
    stage = Path(tmp).resolve()
    fixtures = stage / "source/native/fixtures"
    shutil.copytree(source / "native/fixtures", fixtures)
    shutil.copytree(source / "systems/brick/packages/door", stage / "source/systems/brick/packages/door")
    ramp = stage / "source/style/profiles/anime"
    ramp.mkdir(parents=True)
    shutil.copyfile(source / "style/profiles/anime/programmable-cel-v1.json", ramp / "programmable-cel-v1.json")
    props = fixtures / "props"
    props.mkdir()
    manifest = props / "test.asset.json"
    payload = props / "navigation_ring.glb"
    shutil.copyfile(fixtures / "navigation.asset.json", manifest)
    shutil.copyfile(fixtures / "navigation_ring.glb", payload)
    revision = hashlib.sha256(payload.read_bytes()).hexdigest()
    recipe = fixtures / "navigation.recipe.json"
    authored = json.loads(recipe.read_text())
    authored["static_instances"] = [
        {"id":"secondary-east","asset_manifest":"props/test.asset.json","runtime_sha256":revision,"position_meters":[20,0,0]},
        {"id":"secondary-west","asset_manifest":"props/test.asset.json","runtime_sha256":revision,"position_meters":[-20,0,0]},
    ]
    recipe.write_text(json.dumps(authored))
    project = fixtures / "navigation.project.json"
    authored["static_instances"][1]["casts_scene_shadow"]="false"
    recipe.write_text(json.dumps(authored))
    assert "Static casts_scene_shadow must be boolean" in run(runtime, "--check-project", project, ok=False)
    authored["static_instances"][1]["casts_scene_shadow"]=False
    recipe.write_text(json.dumps(authored))
    source_save = stage / "source-save.json"
    run(runtime, "--check-save", project, source_save)
    bundle = stage / "bundle"
    command = (sys.executable, "-B", source / "native/stage_native_project.py",
               "--root", stage / "source", "--project", project, "--runtime", runtime,
               "--kernel", kernel, "--output", bundle)
    authored["static_instances"][1]["runtime_sha256"] = "0" * 64
    recipe.write_text(json.dumps(authored))
    assert "Static placement revision mismatch: secondary-west" in run(*command, ok=False)
    assert not bundle.exists(), "A stale placement left behind a published bundle"
    authored["static_instances"][1]["runtime_sha256"] = revision
    recipe.write_text(json.dumps(authored))
    run(*command, "--verify")
    index = json.loads((bundle / "bundle.json").read_text())
    names = {entry["path"]:entry["sha256"] for entry in index["files"]}
    relative = "project/native/fixtures/props/navigation_ring.glb"
    assert names[relative] == revision and "project/native/fixtures/props/test.asset.json" in names
    shutil.rmtree(stage / "source")
    relocated = bundle / "bin/fate_native_room"
    copy_save = stage / "copy-save.json"
    run(relocated, "--check-bundle", cwd=stage)
    run(relocated, "--check-save", bundle / index["project"], copy_save, cwd=stage)
    assert json.loads(copy_save.read_text())["layout_sha256"] == json.loads(source_save.read_text())["layout_sha256"]
    (bundle / relative).unlink()
    assert "props/navigation_ring.glb" in run(relocated, "--check-bundle", cwd=stage, ok=False)
    print("Relocated native package retained both static placements, their exact shared GLB, and layout identity; missing prop was rejected.")
