"""Existing local authored v1 paired palette -> exact native Editor binding."""
import copy
import json
import os
import stat
import subprocess
import tempfile
import shutil
import sys
from pathlib import Path

from native_environment_revision_test import create_fixture
from native_saved_project_fork_test import dump, inventory, sha


def invoke_review(exe, root, ui=False):
    """Exact existing inventory contract; raw output persists even on timeout."""
    evidence = Path(tempfile.mkdtemp(prefix="fate-paired-mood-evidence-")).resolve()
    marker = root / ".environment-review-inventory.json"
    rows = []
    linked = False
    for file in sorted(root.rglob("*")):
        st = file.lstat()
        assert st.st_uid == os.getuid()
        if stat.S_ISLNK(st.st_mode):
            assert file == root / "candidate-link.asset.json" and file.readlink() == root / "candidate/navigation.asset.json"
            assert not linked
            linked = True
            continue
        assert file.resolve() == file
        if stat.S_ISDIR(st.st_mode):
            continue
        assert stat.S_ISREG(st.st_mode) and st.st_nlink == 1 and 0 < st.st_size <= 8 * 1024 * 1024
        rows.append({"path": file.relative_to(root).as_posix(), "bytes": st.st_size, "sha256": sha(file)})
    assert 0 < len(rows) <= 256 and sum(row["bytes"] for row in rows) <= 32 * 1024 * 1024
    with marker.open("x") as stream:
        json.dump({"schema": "fate.environment-review-fixture.v1", "files": rows,
                   "candidate_symlink": linked}, stream, sort_keys=True)
    marker_stat = marker.lstat()
    marker_pin = sha(marker)
    print(f"Retained paired Fidelity native raw evidence: {evidence}; fixture: {root}", flush=True)
    result = {"fixture": str(root), "inventory_sha256": marker_pin, "status": "launch-failed"}
    try:
        # This pure CPU verifier starts no runtime/kernel subprocess. Redirect
        # directly to owned exclusive byte files, including a timed-out child.
        with (evidence / "stdout.bin").open("xb") as stdout, (evidence / "stderr.bin").open("xb") as stderr:
            args = [str(exe), str(root / "navigation.project.json"), marker_pin]
            if ui:
                args.append("--paired-mood-ui")
            completed = subprocess.run(args, stdout=stdout, stderr=stderr, timeout=180 if ui else 120)
        result.update(status="exited", returncode=completed.returncode)
    except subprocess.TimeoutExpired:
        result["status"] = "timeout"
        raise
    finally:
        for name in ("stdout.bin", "stderr.bin"):
            path = evidence / name
            if path.is_file():
                result[name] = {"bytes": path.stat().st_size, "sha256": sha(path)}
                print(path.read_bytes().decode("utf-8", errors="replace"), end="", flush=True)
        with (evidence / "result.json").open("x") as stream:
            json.dump(result, stream, sort_keys=True)
    assert completed.returncode == 0, completed.returncode
    expected = (b"Actual reviewed paired Mood Fidelity SDL/Vulkan,4 actor/scene pairs" if ui else
                b"Actual reviewed paired Mood Fidelity,4 actor/scene pairs")
    assert expected in (evidence / "stdout.bin").read_bytes()
    return marker, marker_stat, marker_pin


def retire_marker(marker, expected, digest):
    # Called only after native exit and all independent Python checks passed.
    actual = marker.lstat()
    assert marker.resolve() == marker and stat.S_ISREG(actual.st_mode) and actual.st_nlink == 1
    assert (actual.st_dev, actual.st_ino, actual.st_uid, actual.st_mode, actual.st_size,
            actual.st_mtime_ns, actual.st_ctime_ns) == (expected.st_dev, expected.st_ino, expected.st_uid,
            expected.st_mode, expected.st_size, expected.st_mtime_ns, expected.st_ctime_ns)
    assert sha(marker) == digest
    marker.unlink()


def main(exe, source, ui=False):
    # Reuse the actual confined composed native fixture, not a second runtime.
    root, project, original, recipe = create_fixture(source)
    sys.path.insert(0, str(source / "native/tools"))
    from author_street_moods import SCENE_MOODS

    if ui:
        # Real explicit high-chroma actor marker pigment isolates actor pixels
        # from the existing green/teal static world. Lift both marker surfaces
        # clear of floor so the exact ordinary renderer can show their cores.
        from native_character_revision_test import glb_variant
        def pigment(document):
            document["materials"] = [{"name": "Generic", "pbrMetallicRoughness":
                {"baseColorFactor": [.9, 0, .8, 1], "metallicFactor": 0, "roughnessFactor": 1}}]
            for mesh in document["meshes"]:
                for primitive in mesh["primitives"]:
                    primitive["material"] = 0
        for binding in (original["character"], original["additional_actors"][0]["character"]):
            manifest = root / binding["asset_manifest"]
            data = json.loads(manifest.read_bytes())
            glb = manifest.parent / data["runtime"]["entry"]
            glb.write_bytes(glb_variant(glb.read_bytes(), pigment))
            data["runtime"]["sha256"] = sha(glb)
            dump(manifest, data)
            binding["position_meters"][1] = .12
        dump(project, original)
        # Independently known green/teal environment pigment, no actor data.
        world_manifest = root / original["asset_manifest"]
        world_data = json.loads(world_manifest.read_bytes())
        world_glb = world_manifest.parent / world_data["runtime"]["entry"]
        def world_pigment(document):
            document["materials"] = [{"pbrMetallicRoughness": {"baseColorFactor": [.05, .82, .47, 1]}}]
            for mesh in document["meshes"]:
                for primitive in mesh["primitives"]:
                    primitive["material"] = 0
        world_glb.write_bytes(glb_variant(world_glb.read_bytes(), world_pigment))
        world_data["runtime"]["sha256"] = sha(world_glb)
        dump(world_manifest, world_data)
    fidelity = root / "fidelity"
    actor = json.loads((fidelity / "bishoujo.json").read_bytes())
    # Independent prepared local preset and ramp, not editing the source catalog.
    ramp = fidelity / "paired.ramp.json"
    shutil.copyfile(fidelity / "bishoujo.ramp.json", ramp)
    actor.update(id="paired-fixture", label="Paired fixture", ramp=ramp.name,
                 ramp_sha256=sha(ramp), scene_moods=copy.deepcopy(SCENE_MOODS))
    if ui:
        for mood, exposure in zip(actor["actor_moods"], ([.65, .85, .55], [.8, .7, .6], [.55, .6, .7], [.75, .55, .9])):
            mood["exposure_linear"] = exposure
    candidate = fidelity / "paired.json"
    dump(candidate, actor)

    def variant(name, change):
        data = copy.deepcopy(actor)
        change(data)
        dump(fidelity / (name + ".json"), data)

    if ui:
        variant("unsupported-raster", lambda d: d.update(runtime_supersample=True))
    variant("duplicate-id", lambda d: d.update(id="classic-cel"))
    variant("missing-pair", lambda d: d["scene_moods"].pop("extreme-dramatic"))
    variant("wrong-pair", lambda d: d["scene_moods"].update(other=d["scene_moods"].pop("extreme-dramatic")))
    variant("unknown-field", lambda d: d.update(ignored_shadow_authority=True))
    (fidelity / "duplicate-key.json").write_bytes(candidate.read_bytes().replace(
        b'"id": "paired-fixture"', b'"id": "ignored", "id": "paired-fixture"', 1))
    assert (fidelity / "duplicate-key.json").read_bytes() != candidate.read_bytes()
    variant("wrong-ramp", lambda d: d.update(ramp_sha256="0" * 64))
    wrong_schema = fidelity / "unrecognized.ramp.json"
    raw = json.loads(ramp.read_bytes());raw["unknown"] = True;dump(wrong_schema, raw)
    variant("wrong-ramp-schema", lambda d: d.update(ramp=wrong_schema.name, ramp_sha256=sha(wrong_schema)))
    float_schema = fidelity / "float-version.ramp.json"
    raw = json.loads(ramp.read_bytes());raw["schemaVersion"] = 1.0;dump(float_schema, raw)
    variant("float-version", lambda d: d.update(ramp=float_schema.name, ramp_sha256=sha(float_schema)))
    variant("bad-direction", lambda d: d["actor_moods"][0].update(key=[0, 0, 0]))
    variant("bad-type", lambda d: d["actor_moods"][0].update(key=[True, 0, 0]))
    variant("traversal", lambda d: d.update(ramp="../fidelity/paired.ramp.json"))
    # Capture every owned fixture file; the native exact inventory preflight
    # independently limits all mutable and decoder paths. Retain on any failure.
    before = inventory(root)
    mtime = {k: (root / k).stat().st_mtime_ns for k in before}
    marker, marker_stat, marker_pin = invoke_review(exe, root, ui)
    expected = copy.deepcopy(original)
    expected["fidelity"]["presets"].append({"path": "fidelity/paired.json", "sha256": sha(candidate)})
    expected["fidelity"]["default"] = "paired-fixture"
    assert json.loads(project.read_bytes()) == expected
    after = inventory(root)
    assert after.pop(marker.name) == ("file", marker_pin, marker_stat.st_size)
    assert before.keys() == after.keys() and {k for k in before if before[k] != after[k]} == {project.name}
    assert all((root / k).stat().st_mtime_ns == stamp for k, stamp in mtime.items() if k != project.name)
    retire_marker(marker, marker_stat, marker_pin)
    print(f"Retained exact composed paired-Fidelity fixture: {root}")


if __name__ == "__main__":
    assert len(sys.argv) in (3, 4) and (len(sys.argv) == 3 or sys.argv[3] == "--ui")
    main(Path(sys.argv[1]).resolve(strict=True), Path(sys.argv[2]).resolve(strict=True), len(sys.argv) == 4)
