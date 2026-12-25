"""Check editor staging against saved bytes and prove the exported runtime relocates."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from native_editor_doorless_play_test import stage


def run(*args):
    result = subprocess.run(args, text=True, capture_output=True, timeout=50)
    print(result.stdout + result.stderr, end="")
    assert result.returncode == 0, (result.returncode, args, result.stdout, result.stderr)
    return result.stdout + result.stderr


editor_test, source = (Path(arg).resolve() for arg in sys.argv[1:3])
with tempfile.TemporaryDirectory(prefix="fate-editor-export-") as tmp:
    root = Path(tmp)
    for mode, expected in {
        "empty": "",
        "stale": "Recipe changed on disk",
        "stale-project": "Project changed on disk",
        "exists": "new destination",
        "license": "disallows redistribution",
        "changed-payload": "checksum mismatch",
        "missing-payload": "navigation_ring.glb",
        "fidelity-stale": "changed on disk",
        "fidelity-default": "Verified standalone bundle exported.",
        "transform-then-save": "Verified standalone bundle exported.",
        "dirty-then-save": "Verified standalone bundle exported.",
    }.items():
        folder = root / f"source {mode}"
        output = root / f"exported project {mode}"
        project, recipe = stage(folder, source)
        data = json.loads(project.read_text())
        manifest = project.with_name(data["asset_manifest"])
        fixture = json.loads(manifest.read_text())
        if mode == "license":
            fixture["license"]["redistribution"] = False
            manifest.write_text(json.dumps(fixture))
        elif mode == "exists":
            output.mkdir()
            (output / "keep.txt").write_text("original")
        elif mode == "empty":
            data.pop("asset_manifest")
            data.pop("anime_ramp_profile")
            data["allow_empty_scene"] = True
            # Empty Projects cannot carry static instances.
            r = json.loads(recipe.read_text())
            r.pop("static_instances")
            r.pop("player_spawn_meters")
            recipe.write_text(json.dumps(r))
            project.write_text(json.dumps(data))
        if mode.startswith("fidelity-"):
            profiles = "style/profiles/anime/native-fidelity"
            shutil.copytree(source / profiles, folder / profiles)
            ids = []
            refs = []
            for name in ("classic-cel", "bishoujo", "volumetric-anime"):
                payload = (folder / profiles / (name + ".json")).read_bytes()
                ids.append(json.loads(payload)["id"])
                refs.append({"path": f"../../{profiles}/{name}.json",
                             "sha256": hashlib.sha256(payload).hexdigest()})
            data["fidelity"] = {"default": ids[0], "presets": refs}
            r = json.loads(recipe.read_text())
            direction = [.6, .2, 1]
            r["actor_key_light_overrides"] = {ids[1]: {"direction": direction, "space": "camera"}
                                               if mode == "fidelity-default" else direction}
            recipe.write_text(json.dumps(r))
            project.write_text(json.dumps(data))
        original_project = project.read_bytes()
        original_recipe = recipe.read_bytes()
        log = run(editor_test, project, folder, output, mode)
        assert expected in log
        if mode == "exists":
            assert list(output.iterdir()) == [output / "keep.txt"]
            assert (output / "keep.txt").read_text() == "original"
        elif mode == "fidelity-stale":
            assert project.read_bytes() == original_project + b"  \n"
            assert recipe.read_bytes() == original_recipe
            assert not output.exists()
        elif mode == "fidelity-default":
            expected_project = json.loads(original_project)
            expected_project["fidelity"]["default"] = ids[1]
            assert json.loads(project.read_bytes()) == expected_project
            saved_project = project.read_bytes()
            assert recipe.read_bytes() == original_recipe
            shutil.rmtree(folder)
            shifted = output.rename(root / "fidelity relocated")
            assert (shifted / "project/native/fixtures/navigation.project.json").read_bytes() == saved_project
            assert (shifted / "project/native/fixtures/navigation.recipe.json").read_bytes() == original_recipe
            run(shifted / ("bin/fate_native_room" + editor_test.suffix), "--check-bundle")
        elif mode in {"dirty-then-save", "transform-then-save"}:
            saved = recipe.read_bytes()
            assert saved != original_recipe
            instance = json.loads(saved)["static_instances"][0]
            assert instance["position_meters"] == [9, 0, 0]
            if mode == "transform-then-save":
                assert instance["yaw_degrees"] == 90 and instance["uniform_scale"] == 1.5
            else:
                assert "yaw_degrees" not in instance and "uniform_scale" not in instance
            shutil.rmtree(folder)
            shifted = output.rename(root / f"relocated {mode}")
            exported = shifted / "project/native/fixtures/navigation.recipe.json"
            assert exported.read_bytes() == saved
            run(shifted / ("bin/fate_native_room" + editor_test.suffix), "--check-bundle")
        else:
            assert not output.exists()
            if mode != "stale":
                assert recipe.read_bytes() == original_recipe
    print("Saved editor bytes survived relocation; dirty, empty, stale, non-redistributable and invalid dependency cases did not publish.")
