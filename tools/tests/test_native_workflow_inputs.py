"""Guard Native CI triggers against omissions in real local build inputs."""
from fnmatch import fnmatchcase
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
WORKFLOW = ROOT / ".github/workflows/native-runtime.yml"


def event_paths(text, event):
    block = re.search(r"^  " + event + r":\n(.*?)(?=^  \w|^\S|\Z)", text, re.M | re.S)
    if not block:
        raise AssertionError(f"missing event {event}")
    paths = re.search(r"^    paths:\n((?:^      - .*\n)+)", block[1], re.M)
    if not paths:
        raise AssertionError(f"missing paths for {event}")
    return [line.split("- ", 1)[1].strip().strip('"\'') for line in paths[1].splitlines()]


def build_inputs():
    inputs = {".gitattributes", ".github/workflows/native-runtime.yml", "tools/tests/test_native_workflow_inputs.py",
              "tools/check_dependency_compliance.py", "protocol/compliance/dependency_policy.json"}
    # Follow repository references declared in CMake, including external source directories.
    for cmake in (ROOT / "native").rglob("*.cmake"):
        inputs.add(cmake.relative_to(ROOT).as_posix())
    for cmake in [ROOT / "native/CMakeLists.txt", *(ROOT / "native").rglob("*.cmake")]:
        text = cmake.read_text()
        for reference in re.findall(r'\$\{CMAKE_CURRENT_SOURCE_DIR\}/\.\./([^"\s}]+)', text):
            candidate = ROOT / reference
            if candidate.is_file():
                inputs.add(reference)
            elif candidate.is_dir():
                inputs.update(p.relative_to(ROOT).as_posix() for p in candidate.rglob("*") if p.is_file())
    # Cargo source/build metadata are transitive inputs of the CMake cargo target.
    for path in (ROOT / "runtime/door_core").rglob("*"):
        relative = path.relative_to(ROOT).as_posix()
        if path.is_file() and "/target/" not in relative:
            inputs.add(relative)
    # Resolve project documents, shared profiles, GLB payloads and local Brick directories.
    for project in (ROOT / "native/fixtures").glob("*.project.json"):
        document = json.loads(project.read_text())
        for key in ("recipe", "brick_lockfile", "asset_manifest", "anime_ramp_profile", "anime_lighting_profile"):
            if key not in document:
                continue
            file = (project.parent / document[key]).resolve()
            inputs.add(file.relative_to(ROOT).as_posix())
            data = json.loads(file.read_text())
            if key == "asset_manifest":
                inputs.add((file.parent / data["runtime"]["entry"]).resolve().relative_to(ROOT).as_posix())
            if key == "brick_lockfile":
                for package in data["packages"]:
                    source = package["source"]
                    if source["type"] == "dir" and source["uri"].startswith("file://"):
                        directory = (file.parent / source["uri"][7:]).resolve()
                        inputs.update(p.relative_to(ROOT).as_posix() for p in directory.rglob("*") if p.is_file())
    inputs.update(p.relative_to(ROOT).as_posix() for p in (ROOT / "native").rglob("*") if p.is_file())
    return inputs


class NativeWorkflowInputs(unittest.TestCase):
    def test_each_event_covers_actual_build_and_fixture_inputs(self):
        text = WORKFLOW.read_text()
        for event in ("push", "pull_request"):
            patterns = event_paths(text, event)
            missing = sorted(path for path in build_inputs() if not any(fnmatchcase(path, pattern) for pattern in patterns))
            self.assertEqual([], missing, f"{event} would skip changes to build inputs")

    def test_removed_external_trigger_is_detected(self):
        text = WORKFLOW.read_text()
        for event in ("push", "pull_request"):
            patterns = event_paths(text, event)
            for dependency in ("runtime/door_core/src/lib.rs", "style/rendering/anime/FateRamp.hlsl",
                               "style/profiles/anime/programmable-cel-v1.json",
                               "systems/brick/packages/door/manifest.json"):
                reduced = [pattern for pattern in patterns if not fnmatchcase(dependency, pattern)]
                self.assertFalse(any(fnmatchcase(dependency, pattern) for pattern in reduced))
                self.assertIn(dependency, build_inputs())

    def test_locked_fixture_manifests_are_byte_stable(self):
        import hashlib
        for lock in (ROOT / "native/fixtures").glob("*.brick.lock.json"):
            for package in json.loads(lock.read_bytes())["packages"]:
                source = package["source"]
                if source["type"] != "dir" or not source["uri"].startswith("file://"):
                    continue
                manifest = (lock.parent / source["uri"][7:] / "manifest.json").resolve()
                attr = subprocess.check_output(
                    ["git", "check-attr", "eol", "--", manifest.relative_to(ROOT).as_posix()],
                    cwd=ROOT, text=True).rstrip()
                self.assertTrue(attr.endswith(": eol: lf"), attr)
                self.assertEqual(package["checksum"], "sha256:" + hashlib.sha256(manifest.read_bytes()).hexdigest())

    def test_trigger_guard_runs_in_ci(self):
        self.assertIn("python -m unittest discover -s tools/tests -p test_native_workflow_inputs.py", WORKFLOW.read_text())

    def test_native_policy_runs_without_editor_or_cargo_metadata(self):
        # This also exercises the real patch-only policy, which used to reopen
        # the omitted Cargo and pnpm files after scanning the Native lock.
        with tempfile.TemporaryDirectory() as scratch:
            report = Path(scratch) / "report.json"
            command = [sys.executable, str(ROOT / "tools/check_dependency_compliance.py"),
                       "--native-only", "--native-lock", str(ROOT / "native/dependencies.lock.json"),
                       "--policy", str(ROOT / "protocol/compliance/dependency_policy.json"),
                       "--report-json", str(report)]
            result = subprocess.run(command, cwd=scratch, capture_output=True, text=True)
            self.assertEqual(0, result.returncode, result.stderr or result.stdout)
            summary = json.loads(report.read_text())["summary"]
            self.assertEqual(0, summary["cargo_packages"])
            self.assertEqual(0, summary["pnpm_packages"])
            self.assertGreater(summary["native_packages"], 0)


if __name__ == "__main__":
    unittest.main()
