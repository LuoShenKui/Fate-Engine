"""Actual CPU scene-motion transactions on one complete-local ordinary Project.
Uses existing repository technical rig and existing two-clip quaternion data.
No renderer/Play/export or artist acceptance.
"""
import hashlib
import os
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from make_same_rig_motion_fixture import make_document, write_glb
from native_editor_bind_character_test import add_character, renderable_rig


def sha(p):
    with p.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def inventory(root):
    out = {}
    for p in root.rglob("*"):
        assert not p.is_symlink() and (p.is_dir() or p.is_file())
        if p.is_file():
            out[p.relative_to(root).as_posix()] = sha(p)
    return out


def write(p, value):
    p.write_text(json.dumps(value, indent=2) + "\n")


def pin_inventory(base):
    rows = []
    marker = base / ".inventory.json"
    for p in sorted(base.rglob("*")):
        assert not p.is_symlink() and (p.is_file() or p.is_dir())
        if p.is_file() and p != marker:
            st = p.stat()
            assert st.st_nlink == 1 and 0 < st.st_size <= 8 * 1024 * 1024
            rows.append({"path": p.relative_to(base).as_posix(), "size": st.st_size, "sha256": sha(p)})
    assert 0 < len(rows) <= 256 and sum(x["size"] for x in rows) <= 32 * 1024 * 1024
    write(marker, {"schema": "fate.scene-motion-bind-cpu-fixture.v1", "files": rows})
    return sha(marker)


def repointed_recipe_negative(driver, base):
    wrong = Path(tempfile.mkdtemp(prefix="fate-scene-bind-")).resolve()
    shutil.copytree(base, wrong, dirs_exist_ok=True)
    root = wrong / "project"
    project = root / "navigation.project.json"
    outside = wrong / "outside-recipe.json"
    outside.write_bytes((root / "navigation.recipe.json").read_bytes())
    doc = json.loads(project.read_bytes())
    doc["recipe"] = str(outside)
    write(project, doc)
    pin = pin_inventory(wrong)
    before = inventory(wrong)
    p = subprocess.run([str(driver), str(wrong), pin], cwd=wrong, capture_output=True, text=True, timeout=25)
    assert p.returncode == 1 and "requires exact local Recipe/environment/lock/ramp descriptor" in p.stderr
    assert inventory(wrong) == before and not (wrong / "generated-negative-descriptors").exists()
    (wrong / "repointed.stdout").write_text(p.stdout)
    (wrong / "repointed.stderr").write_text(p.stderr)
    print(f"Retained generated repointed-descriptor refusal evidence: {wrong}")
    return {"inventory_sha256": pin, "project_sha256": sha(project),
            "outside_recipe_sha256": sha(outside), "stderr_sha256": sha(wrong / "repointed.stderr")}


def run(driver, repo, base, ui=False, audition=False):
    root = base / "project"
    root.mkdir()
    pins = {}
    def cp(rel, dst):
        original = repo / rel
        target = root / dst
        target.parent.mkdir(parents=True, exist_ok=True)
        pins[original] = sha(original)
        shutil.copyfile(original, target)
        assert sha(target) == pins[original]
    for n in ("navigation.project.json", "navigation.recipe.json",
              "navigation.brick.lock.json", "navigation.asset.json", "navigation_ring.glb"):
        cp("native/fixtures/" + n, n)
    ramp = "style/profiles/anime/programmable-cel-v1.json"
    cp(ramp, ramp)
    presets = []
    for p in sorted((repo / "style/profiles/anime/native-fidelity").iterdir()):
        assert p.is_file() and not p.is_symlink()
        path = p.relative_to(repo).as_posix()
        cp(path, path)
        if not p.name.endswith(".ramp.json"):
            presets.append({"path": path, "sha256": sha(root / path)})
    # Initial ordinary scene is unanimated and has no new Brick or actor.
    # The complete local dependency seal is intentional; existing legacy
    # projects with nonlocal inputs are outside this new reviewed operation.
    project = root / "navigation.project.json"
    recipe = root / "navigation.recipe.json"
    doc = json.loads(project.read_bytes())
    doc["anime_ramp_profile"] = ramp
    doc["fidelity"] = {"default": "classic-cel", "presets": presets}
    write(project, doc)
    value = json.loads(recipe.read_bytes())
    value["steps"] = []
    write(recipe, value)
    lock = root / "navigation.brick.lock.json"
    value = json.loads(lock.read_bytes())
    value["packages"] = []
    write(lock, value)
    original_rig = repo / "native/fixtures/skinned_triangle.glb"
    pins[original_rig] = sha(original_rig)
    manifest = add_character(project, "scene-rig", renderable_rig(original_rig.read_bytes()), "scene-rig.glb")
    # Reuse existing generator's actual two source rotations/times, align only
    # source node naming and rest to the repository fixture's Root/Child rig.
    source, binary = make_document()
    source["nodes"] = [{"name": "Root", "children": [1]}, {"name": "Child", "translation": [1, 0, 0]}]
    glb = base / "two-clips.glb"
    write_glb(glb, source, binary)
    source["nodes"][0].pop("children")
    source["scenes"][0]["nodes"] = [0, 1]
    wrong = base / "wrong-parent.glb"
    write_glb(wrong, source, binary)
    motion_sha, wrong_sha = sha(glb), sha(wrong)
    assert manifest == "characters/scene-rig.asset.json"
    (base / ".fixture-marker").write_bytes(b"FATE_SCENE_MOTION_BIND_CPU_DISPOSABLE_V1\n")
    pin = pin_inventory(base)
    before = inventory(root)
    initial = json.loads(project.read_bytes())
    negative = repointed_recipe_negative(driver, base)
    assert sha(base / ".inventory.json") == pin and inventory(root) == before
    env = {k: v for k, v in os.environ.items() if not k.startswith("FATE_NATIVE_")}
    if ui:
        env.pop("DISPLAY", None)
        env.pop("WAYLAND_DISPLAY", None)
        # Created after generated inventory would make an unexpected input.
        # Use the existing owned fixture directory itself for XDG runtime.
        env.update(FATE_NATIVE_RENDERER="vulkan", LP_NUM_THREADS="1", XDG_RUNTIME_DIR=str(base))
    try:
        p = subprocess.run([str(driver), str(base), pin], env=env if ui else None,
                           cwd=base, capture_output=True, text=True, timeout=110 if ui else 65)
    except subprocess.TimeoutExpired as e:
        if audition:
            (base / "driver.stdout").write_bytes(e.stdout or b"")
            (base / "driver.stderr").write_bytes(e.stderr or b"")
        raise
    (base / "driver.stdout").write_text(p.stdout)
    (base / "driver.stderr").write_text(p.stderr)
    print(p.stdout, end="")
    print(p.stderr, end="", file=sys.stderr)
    if audition:
        assert p.returncode == 0 and "ACTUAL_SCENE_MOTION_AUDITION_UI" in p.stdout
        pixels = [line.split(",") for line in p.stdout.splitlines() if line.startswith("SceneMotionAuditionPixels,")]
        assert len(pixels) == 3 and [float(row[1]) for row in pixels] == [.25, .5, .75]
        changed = [int(row[2]) for row in pixels]
        assert min(changed) >= 0 and max(changed) >= 16
        after = inventory(root)
        assert set(after) == set(before) and {k for k in before if before[k] != after[k]} == {project.name}
        initial["character"] = {"asset_manifest": manifest, "position_meters": [2.125, 1.0, .25], "binding": "scene"}
        assert json.loads(project.read_bytes()) == initial
        assert all(sha(p) == h for p, h in pins.items()) and sha(glb) == motion_sha and sha(wrong) == wrong_sha
        receipt = {"mode":"actual-readonly-scene-motion-audition-ui", "initial_actor_binding_api_only":True,
                   "actual_sdl_audition_two_rows":True, "actual_nontrivial_phases":3,
                   "actual_changed_rgba_pixels_vs_phase_zero":changed, "actual_failed_resource_drain":True,
                   "actual_wrong_parent_refusal":True, "repointed_recipe_refusal":negative, "saved_project_sha256":after[project.name],
                   "source_motion_glb_sha256":motion_sha, "generated_inventory_sha256":pin,
                   "no_stage_or_bind":True, "native_play":False, "art_accepted":False}
        write(base / "receipt.json", receipt)
        print(json.dumps(receipt, sort_keys=True))
        return
    assert p.returncode == 0 and ("ACTUAL_SCENE_MOTION_BIND_UI" if ui else "ACTUAL_SCENE_MOTION_BIND_CPU") in p.stdout
    rows = [line.split(",") for line in p.stdout.splitlines() if line.startswith("SceneMotionBinding,")]
    assert len(rows) == 1 and len(rows[0]) == 3
    _, old, new = rows[0]
    assert old != new and old.startswith("motion-") and new.startswith("motion-")
    after = inventory(root)
    assert set(after)-set(before) == {old, new} and set(before)-set(after) == set()
    assert {k for k in before if before[k] != after[k]} == {project.name}
    assert all(sha(p) == h for p, h in pins.items())
    assert sha(glb) == motion_sha and sha(wrong) == wrong_sha
    initial["character"] = {"asset_manifest": manifest, "position_meters": [2.125, 1.0, .25],
                            "binding": "scene", "motion": {"path": new, "sha256": after[new]}}
    assert json.loads(project.read_bytes()) == initial
    # Existing independent packaging closure collector only; no actual
    # shipping package build or Player execution in this CPU scope.
    sys.path.insert(0, str(repo / "native"))
    from stage_native_project import Closure
    closure = Closure(root)
    assert closure.collect(project) == Path(project.name)
    consumed = {p.as_posix(): digest for p, digest in closure.inputs.items()}
    assert consumed[new] == after[new] and old not in consumed
    assert "two-clips.glb" not in consumed and "wrong-parent.glb" not in consumed
    receipt = {
        "mode": "ui-scene-motion-stage-bind-replace" if ui else "cpu-scene-motion-stage-bind-replace",
        "refusals": [line.split(",")[1] for line in p.stdout.splitlines() if line.startswith("SceneMotionRefusal,")],
        "old_staged_sha256": after[old],
        "bound_staged_sha256": after[new],
        "source_motion_glb_sha256": motion_sha,
        "generated_inventory_sha256": pin,
        "repointed_recipe_refusal": negative,
        "owned_negative_descriptor_sha256": inventory(base / "generated-negative-descriptors"),
        "saved_project_sha256": after[project.name],
        "consumed_files": len(consumed),
        "source_unchanged": True,
        "old_unbound_clip_retained_and_not_consumed": True,
        "actual_editor_ui": ui, "native_play": False, "art_accepted": False,
    }
    write(base / "receipt.json", receipt)
    print(json.dumps(receipt, sort_keys=True))


if __name__ == "__main__":
    assert len(sys.argv) == 3 or (len(sys.argv) == 4 and sys.argv[3] in ("--ui", "--audition"))
    driver, repo = (Path(p).resolve(strict=True) for p in sys.argv[1:3])
    ui = len(sys.argv) == 4
    audition = ui and sys.argv[3] == "--audition"
    base = Path(tempfile.mkdtemp(prefix="fate-scene-bind-")).resolve()
    try:
        run(driver, repo, base, ui, audition)
    except BaseException:
        print(f"Retained exact generated failed fixture: {base}", flush=True)
        raise
    print(f"Retained generated CPU fixture and receipt: {base}", flush=True)
