"""Stage a real native scene without any door or generated placeholder Brick."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

def stage(root, source):
    fixtures = root / "native/fixtures"
    shutil.copytree(source / "native/fixtures", fixtures)
    ramp = root / "style/profiles/anime"
    ramp.mkdir(parents=True)
    shutil.copyfile(source / "style/profiles/anime/programmable-cel-v1.json", ramp / "programmable-cel-v1.json")
    prop = fixtures / "props"
    prop.mkdir()
    for name in ("navigation.asset.json", "navigation_ring.glb"):
        shutil.copyfile(fixtures / name, prop / name)
    revision = hashlib.sha256((prop / "navigation_ring.glb").read_bytes()).hexdigest()
    recipe = fixtures / "navigation.recipe.json"
    # Keep the player spawn to exercise both actual Jolt movement setup and
    # the renderer. Remove the only Brick, and make the unused lock empty.
    authored = json.loads(recipe.read_text())
    authored["steps"] = []
    lock = fixtures / "navigation.brick.lock.json"
    manifest = json.loads(lock.read_text())
    manifest["packages"] = []
    lock.write_text(json.dumps(manifest))
    authored["static_instances"] = [{
        "id": "prop", "asset_manifest": "props/navigation.asset.json",
        "runtime_sha256": revision, "position_meters": [3, 0, 0]
    }]
    recipe.write_text(json.dumps(authored))
    return fixtures / "navigation.project.json", recipe


def main():
    runtime, source = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
    with tempfile.TemporaryDirectory(prefix="fate-editor-doorless-play-") as tmp:
        root = Path(tmp)
        project, recipe = stage(root, source)
        persisted = recipe.read_bytes()
        result = subprocess.run([runtime, "--smoke-editor-play", project],
                                cwd=root, text=True, capture_output=True, timeout=35)
        print(result.stdout, end="")
        print(result.stderr, end="", file=sys.stderr)
        assert result.returncode == 0, result.returncode
        assert result.stdout.count("8 runtime frames") == 2 and "different frame for an unsaved placement" in result.stdout
        assert recipe.read_bytes() == persisted, "Play wrote to the saved Recipe"


if __name__ == "__main__":
    main()
