"""Cook and bind raw character assets with the production native edit service."""
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile

from native_character_revision_test import glb_variant
from native_editor_bind_character_test import renderable_rig
from native_editor_doorless_play_test import stage


def main():
    driver, runtime, source = map(Path, sys.argv[1:])
    with tempfile.TemporaryDirectory(prefix="fate-raw-character-") as tmp:
        root = Path(tmp)
        project, recipe = stage(root/"project", source)
        initial_recipe = json.loads(recipe.read_bytes())
        del initial_recipe["player_spawn_meters"]  # Fixed overhead comparison.
        recipe.write_text(json.dumps(initial_recipe))
        before_project, before_recipe = project.read_bytes(), recipe.read_bytes()
        rig = renderable_rig((project.parent/"skinned_triangle.glb").read_bytes())
        outside = root/"author inputs"
        outside.mkdir()

        def input_file(name, data):
            path = outside/name
            path.write_bytes(data)
            return path

        valid = input_file("Original Rig.GLB", rig)
        bad = input_file("Broken.glb", b"not an actual GLB at all")
        static = input_file("No Skin.glb", (project.parent/"navigation_ring.glb").read_bytes())
        nonormal = input_file("No Normals.glb", (project.parent/"skinned_triangle.glb").read_bytes())
        external = input_file("External buffer.glb", glb_variant(rig,
            lambda glb: glb["buffers"][0].update(uri="external.bin")))
        oversized = outside/"Oversize.vrm"
        with oversized.open("wb") as out:
            out.truncate(128*1024*1024+1)

        def run(*args, expect_ok=True):
            result = subprocess.run(args, cwd=root, capture_output=True,text=True,timeout=35)
            print(result.stdout+result.stderr,end="")
            assert (result.returncode==0)==expect_ok, (result.returncode,args)
            return result.stdout+result.stderr

        def reject(file, mode, fragment):
            assert fragment in run(driver,project,file,f"raw-{mode}")
            assert not list(project.parent.glob("character-*"))
            assert project.read_bytes()==before_project+(b"\n" if mode=="stale-project" else b"")
            assert recipe.read_bytes()==before_recipe
            if mode=="stale-project":
                project.write_bytes(before_project)

        reject(valid, "dirty", "saved Project")
        reject(valid, "no-rights", "author, source and license")
        reject(valid, "stale-project", "changed on disk")
        reject(valid, "renderer-refuses", "simulated renderer refusal")
        reject(bad, "broken", "complete GLB")
        reject(static, "no-skin", "Unsupported")
        reject(nonormal, "no-normals", "nonzero vertex normals")
        reject(external, "external", "Unsupported embedded GLB")
        reject(oversized, "oversized", "128 MiB")

        def pixels(the_project):
            smoke=run(runtime,"--smoke-project-headless",the_project)
            match=re.search(r"8 runtime frames, (\d+) non-clear pixels",smoke)
            assert match
            return int(match.group(1))

        empty=pixels(project)
        run(driver,project,valid,"raw-success")
        copied=verify_cooked(project,valid,rig,redistributable=True)
        assert recipe.read_bytes()==before_recipe and valid.read_bytes()==rig
        valid.unlink()
        assert pixels(project)>empty
        assert hashlib.sha256(copied.read_bytes()).hexdigest()==copied.parent.name.removeprefix("character-")

        # Retain the file type's original embedded extension in the bytes;
        # this synthetic VRM payload tests ingestion, not broad VRM compliance.
        def vrm_metadata(model):
            model.update(extensionsUsed=["VRM"],extensions={"VRM":{"specVersion":"0.0"}})
        vrm_bytes=glb_variant(rig,vrm_metadata)
        vrm=input_file("Original Rig.vrm",vrm_bytes)
        restricted, _ = stage(root/"restricted",source)
        run(driver,restricted,vrm,"raw-restricted")
        verify_cooked(restricted,vrm,vrm_bytes,redistributable=False)
        vrm.unlink()
        run(runtime,"--check-project",restricted)
        failed=root/"denied-bundle"
        report=run(sys.executable,"-B",source/"native/stage_native_project.py","--root",root/"restricted",
            "--project",restricted,"--output",failed,
            "--runtime",runtime,"--kernel",runtime.with_name("fate_world_kernel"+runtime.suffix),expect_ok=False)
        assert "disallows redistribution" in report and not failed.exists()
        print("Raw GLB and embedded VRM payloads reopened after originals were deleted; redistribution denial held.")


def verify_cooked(project, input_file, payload, redistributable):
    expected=hashlib.sha256(payload).hexdigest()
    placement=json.loads(project.read_bytes())["character"]
    assert placement=={"asset_manifest":f"character-{expected}/character.asset.json",
        "position_meters":[2.125,1.0,0.25],"binding":"scene"}
    manifest=project.parent/placement["asset_manifest"]
    data=json.loads(manifest.read_bytes())
    assert data["asset"]["type"]=="CharacterAsset"
    assert data["runtime"]=={"format":"glb","entry":"character.glb","sha256":expected}
    assert data["license"]=={"id":"MIT","commercial_use":True,
        "redistribution":redistributable,"derivatives":True,"attribution":"required"}
    assert data["provenance"]=={"author":"Fate fixture","source":"Repository synthetic fixture"}
    copied=manifest.parent/"character.glb"
    assert copied!=input_file and copied.read_bytes()==payload
    return copied


if __name__=="__main__":
    main()
