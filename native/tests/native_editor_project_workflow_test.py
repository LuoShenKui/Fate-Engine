"""Run the same-project authoring acceptance against the actual relocated runtime."""
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def run(*args):
    result = subprocess.run(args, text=True, capture_output=True, timeout=65, check=False)
    print(result.stdout + result.stderr, end="")
    assert result.returncode == 0, (result.returncode, args)
    return result.stdout + result.stderr


driver, source, pinned_avatar, pinned_walk = (Path(arg).resolve() for arg in sys.argv[1:5])
with tempfile.TemporaryDirectory(prefix="fate-native-authoring-") as temporary:
    root = Path(temporary)
    project = root / "New Project"
    files = root / "Authoring Inputs"
    files.mkdir()
    environment = files / "Environment.glb"
    avatar = files / "Avatar.vrm"
    shutil.copyfile(source / "native/fixtures/navigation_ring.glb", environment)
    shutil.copyfile(pinned_avatar, avatar)
    shutil.copyfile(pinned_walk, files / "move.motion.json")
    walk = json.loads(pinned_walk.read_text())
    # Two diagnostic held poses derived from the pinned walk; not shipping animations.
    for role, index in (("idle", 0), ("air", -1)):
        held = dict(walk, duration_seconds=1, tracks=[
            dict(track, rotation_xyzw=[[0, *track["rotation_xyzw"][index][1:]]])
            for track in walk["tracks"]
        ])
        (files / f"{role}.motion.json").write_text(json.dumps(held))
    bundle = root / "Native Export"
    run(driver, project, environment, avatar, files, bundle)
    descriptor = (project / "fate.project.json").read_bytes()
    recipe = (project / "scene.recipe.json").read_bytes()
    assert json.loads(recipe)["static_instances"][0]["collision_mode"] == "visual_only"
    local_runtime = driver.with_name("fate_native_room" + driver.suffix)
    play = run(local_runtime, "--smoke-editor-play", project / "fate.project.json")
    assert "returned with Recipe and undo intact" in play
    assert (project / "fate.project.json").read_bytes() == descriptor
    assert (project / "scene.recipe.json").read_bytes() == recipe
    shutil.rmtree(files)
    shutil.rmtree(project)
    relocated = bundle.rename(root / "Relocated Release")
    assert (relocated / "project/fate.project.json").read_bytes() == descriptor
    assert (relocated / "project/scene.recipe.json").read_bytes() == recipe
    runtime = relocated / ("bin/fate_native_room" + driver.suffix)
    run(runtime, "--check-bundle")
    trace = run(runtime, "--smoke-bundle-headless")
    assert "fate.anime.native.bishoujo" in trace
    assert "8 runtime frames" in trace
