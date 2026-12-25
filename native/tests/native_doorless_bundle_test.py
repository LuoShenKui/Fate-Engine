"""Export and relocate a genuine scene with a player and prop, but no Bricks."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from native_editor_doorless_play_test import stage


def run(*command, cwd, ok=True):
    result = subprocess.run(command, cwd=cwd, text=True, capture_output=True, timeout=35)
    output = result.stdout + result.stderr
    print(output, end="")
    assert (result.returncode == 0) == ok, (result.returncode, command, output)
    return output


def main():
    runtime, source = Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve()
    kernel = runtime.with_name("fate_world_kernel" + runtime.suffix)
    with tempfile.TemporaryDirectory(prefix="fate-doorless-bundle-") as tmp:
        root = Path(tmp)
        project, recipe = stage(root / "source", source)
        original = recipe.read_bytes()
        props = recipe.parent / "props"
        revision = hashlib.sha256((props / "navigation_ring.glb").read_bytes()).hexdigest()
        source_save = root / "source-save.json"
        run(runtime, "--check-save", project, source_save, cwd=root)
        bundle = root / "bundle-for-staging"
        run(sys.executable, "-B", source / "native/stage_native_project.py",
            "--root", root / "source", "--project", project, "--runtime", runtime,
            "--kernel", kernel, "--output", bundle, "--verify", cwd=root)
        assert recipe.read_bytes() == original
        manifest = json.loads((bundle / "bundle.json").read_text())
        indexed = {entry["path"]: entry["sha256"] for entry in manifest["files"]}
        relative = "project/native/fixtures/props/navigation_ring.glb"
        assert indexed[relative] == revision
        assert not any(path.startswith("project/systems/brick/") for path in indexed)
        shutil.rmtree(root / "source")
        bundle = bundle.rename(root / "relocated")
        executable = bundle / "bin" / runtime.name
        entry = bundle / manifest["project"]
        copy_save = root / "copy-save.json"
        run(executable, "--check-save", entry, copy_save, cwd=root)
        assert copy_save.read_bytes() == source_save.read_bytes()
        assert json.loads(copy_save.read_text())["snapshot"]["doors"] == []
        run(executable, "--check-world", entry, cwd=root)
        report = root / "check.json"
        run(executable, "--check-bundle", "--receipt", report, cwd=root)
        data = json.loads(report.read_text())
        assert data["result"] == "passed" and data["stages"] == {
            "file_integrity": "passed", "project_closure": "passed",
            "world_kernel": "passed", "offscreen_graphics_smoke": "not_run",
        }
        if "--graphics" in sys.argv:
            report = root / "graphics.json"
            output = run(executable, "--smoke-bundle-headless", "--receipt", report, cwd=root)
            data = json.loads(report.read_text())
            assert data["result"] == "passed" and set(data["stages"].values()) == {"passed"}
            assert data["graphics"] == {
                "backend": "Vulkan", "submitted_frames": 8, "desktop_swapchain_tested": False,
            }
            assert "8 runtime frames" in output and "non-clear pixels" in output
            assert data["art_acceptance"] == "not_run"
        payload = bundle / relative
        original_payload = payload.read_bytes()
        payload.unlink()
        missing = root / "missing.json"
        output = run(executable, "--check-bundle", "--receipt", missing, cwd=root, ok=False)
        assert relative in output and json.loads(missing.read_text())["stages"]["file_integrity"] == "failed"
        payload.write_bytes(original_payload[:-1] + bytes([original_payload[-1] ^ 1]))
        modified = root / "modified.json"
        output = run(executable, "--check-bundle", "--receipt", modified, cwd=root, ok=False)
        data = json.loads(modified.read_text())
        assert relative in output and data["stages"]["file_integrity"] == "failed"
        assert data["stages"]["world_kernel"] == "not_run"
        print("Relocated doorless package retained the verified prop. Missing and modified bytes failed before world startup.")


if __name__ == "__main__":
    main()
