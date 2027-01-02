"""One exact existing CC0 scene-clip fixture, native SDL editor and finite Play.
No interactive OS window, no player locomotion import, no new art/event/rig.
"""
import copy
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import sys
import tempfile

from native_composed_editor_game_test import local, sha, tree
from native_composed_editor_operator_fixture import run_capture
from native_shino_clip_conversion_fixture import convert as convert_existing_clip, exact as exact_clip_input

SHINO = "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"
MOTION = "d861387b036211b68859c29d218a5538de35e7e425fb5d6700b4d286e53f94e2"
CONVERTED = "fe6cd588f114393b58dcd016b5209b21e0d5a272d771412e0deca943667150da"
STAGED = "804ec5124ef8874163f39441886c8ead96cab1d577831e07961aaeab68401786"
STAGED_NAME = "motion-" + STAGED + ".motion.json"
SPRINGS = ["HairJoint-1906a1ce-1b58-4a73-8500-32a1e759a35c", "J_Sec_L_SkirtBack"]
SUMMARY = re.compile(r"^Native clip hitstop: cues=(\d+); held=(\d+); published=(\d+); actor-view frames=(\d+); spring-ticks=(\d+); spring-fallbacks=(\d+)$", re.M)


def write(p, obj):
    p.write_text(json.dumps(obj, indent=2) + "\n")


def stage(repo, shino, root, from_import=False):
    """Same existing stage_character_render.cmake scene clip/FIDELITY fixture,
    excluding unused assets; seed spring roots from its authored-hitstop gate.
    No authored cadence or event marker at seed. This is fixture setup, not UI.
    """
    assert sha(shino) == SHINO
    inputs = {}
    def cp(rel):
        source = repo / rel
        dest = root / (Path(rel).name if from_import and rel.startswith("native/fixtures/") else rel)
        assert source.is_file()
        dest.parent.mkdir(parents=True, exist_ok=True)
        inputs[source] = sha(source)
        shutil.copyfile(source, dest)
        assert sha(dest) == inputs[source]
        return dest
    folder = root if from_import else root / "native/fixtures"
    for n in ("navigation.project.json", "navigation.recipe.json", "navigation.brick.lock.json",
              "navigation.asset.json", "navigation_ring.glb", "shino_arm_motion_receipt.json",
              "shino_face_field_diagnostic.png", "shino_material_profile.json"):
        cp("native/fixtures/" + n)
    cp("systems/brick/packages/door/manifest.json")
    cp("style/profiles/anime/programmable-cel-v1.json")
    shutil.copyfile(shino, folder / "actor.vrm")
    assert sha(folder / "actor.vrm") == SHINO
    assert sha(folder / "shino_arm_motion_receipt.json") == MOTION
    write(folder / "actor.asset.json", {
        "asset": {"id": "fate.asset.shino-fixture"},
        "runtime": {"format": "glb", "entry": "actor.vrm", "sha256": SHINO},
        "license": {"id": "CC0-1.0"},
        "compatibility": {"engine": ">=0.1.0", "fate_asset_protocol": ">=0.1 <0.2"},
        "dependencies": [],
    })
    material = folder / "shino_material_profile.json"
    m = json.loads(material.read_bytes())
    m["materials"]["F00_000_00_Face_00_SKIN"]["face_field"] = {
        "png": "shino_face_field_diagnostic.png",
        "sha256": sha(folder / "shino_face_field_diagnostic.png"),
        "head": "J_Bip_C_Head", "softness": .05, "seam": .035, "shadow": .20, "light": .83,
    }
    write(material, m)
    doc = json.loads((folder / "navigation.project.json").read_bytes())
    doc["character"] = {
        "asset_manifest": "actor.asset.json", "position_meters": [3.4, 0, 0],
        **({} if from_import else {"motion": {"path": "shino_arm_motion_receipt.json", "sha256": MOTION}}),
        "material_profile": {"path": material.name, "sha256": sha(material)},
        "secondary_spring_roots": SPRINGS,
    }
    if from_import:
        # New actual local authoring Project, same scene/Brick and technical
        # source bytes; only local path spelling changes. No bound motion.
        doc["anime_ramp_profile"] = "style/profiles/anime/programmable-cel-v1.json"
        lock = folder / "navigation.brick.lock.json"
        value = json.loads(lock.read_bytes())
        door = value["packages"][0]
        assert len(value["packages"]) == 1 and door["package"] == "fate.door.basic"
        assert door["source"] == {"type": "dir", "uri": "file://../../systems/brick/packages/door"}
        door["source"]["uri"] = "file://systems/brick/packages/door"
        write(lock, value)
        # Exact prior actual conversion, not new artist motion or a synthetic
        # substitute. Recreate the deterministic representation only.
        rig = exact_clip_input(shino, SHINO, 32*1024*1024)
        prior = exact_clip_input(repo / "native/fixtures/shino_arm_motion_receipt.json", MOTION, 4096)
        glb = convert_existing_clip(rig, json.loads(prior))
        assert hashlib.sha256(glb).hexdigest() == CONVERTED
        with (folder / "converted-existing-clip.glb").open("xb") as output:
            output.write(glb)
    presets = []
    for n in ("classic-cel", "bishoujo", "volumetric-anime"):
        rel = "style/profiles/anime/native-fidelity/" + n + ".json"
        dest = cp(rel)
        presets.append({"path": rel if from_import else "../../" + rel, "sha256": sha(dest)})
        # Native fidelity may consume additional ramp files in the same source
        # folder, so clone the exact known existing small catalog as in CMake.
    for source in sorted((repo / "style/profiles/anime/native-fidelity").rglob("*")):
        assert not source.is_symlink()
        if source.is_file():
            rel = source.relative_to(repo).as_posix()
            if source not in inputs:
                cp(rel)
    doc["fidelity"] = {"default": "classic-cel", "presets": presets}
    project = folder / "actor.project.json"
    write(project, doc)
    return project, inputs


def inventory(root, base, from_import=False):
    rows = []
    for p in sorted(root.rglob("*")):
        assert not p.is_symlink() and (p.is_file() or p.is_dir())
        if p.is_file():
            st = p.stat()
            assert st.st_nlink == 1 and 0 < st.st_size <= 32 * 1024 * 1024
            rows.append({"path": p.relative_to(root).as_posix(), "size": st.st_size, "sha256": sha(p)})
    assert 0 < len(rows) <= 256 and sum(x["size"] for x in rows) <= 32 * 1024 * 1024
    p = base / ".operator-inventory.json"
    write(p, {"schema": "fate.scene-motion-import-operator-fixture.v1" if from_import else "fate.scene-motion-operator-fixture.v1", "files": rows})
    return sha(p)


def cue(log, published):
    rows = SUMMARY.findall(log)
    assert len(rows) == 1 and tuple(map(int, rows[0])) == (2, 12, published, 132, 120, 0), rows
    assert "GPU smoke test submitted 132 frames" in log and "Jolt collision probe settled on the floor." in log
    return list(map(int, rows[0]))


def run(room, player, repo, shino, base, from_import=False):
    root = base / "source"
    root.mkdir()
    (base / ".operator-fixture").write_bytes(b"FATE_SCENE_MOTION_IMPORT_OPERATOR_DISPOSABLE_V1\n" if from_import else b"FATE_SCENE_MOTION_OPERATOR_DISPOSABLE_V1\n")
    project, inputs = stage(repo, shino, root, from_import)
    before = tree(root)
    original = json.loads(project.read_bytes())
    project_rel = project.relative_to(root).as_posix()
    pin = inventory(root, base, from_import)
    env = {k: v for k, v in os.environ.items() if not k.startswith("FATE_NATIVE_")}
    env.pop("DISPLAY", None)
    env.pop("WAYLAND_DISPLAY", None)
    xdg = base / "xdg"
    xdg.mkdir(mode=0o700)
    env.update(FATE_NATIVE_RENDERER="vulkan", LP_NUM_THREADS="1", XDG_RUNTIME_DIR=str(xdg))
    mode = "--smoke-test-scene-motion-import-operator" if from_import else "--smoke-test-scene-motion-operator"
    operator = run_capture(base / "operator", room, mode, base, pin, env=env, timeout=360)
    if from_import:
        assert "ACTUAL_SCENE_MOTION_INITIAL_IMPORT" in operator and "motion" not in original["character"]

    assert "ACTUAL_SCENE_MOTION_OPERATOR" in operator and operator.count("SceneMotionOperatorFinitePlay,Vulkan,132") == 1
    finite = cue(operator, 24)
    after = tree(root)
    assert set(after) == set(before) | ({STAGED_NAME} if from_import else set())
    assert {k for k in before if before[k] != after[k]} == {project_rel}
    if from_import:
        assert STAGED_NAME not in before and sha(root / STAGED_NAME) == STAGED
        assert sha(root / "converted-existing-clip.glb") == CONVERTED

    saved = json.loads(project.read_bytes())
    expected = copy.deepcopy(original)
    if from_import:
        expected["character"]["motion"] = {"path": STAGED_NAME, "sha256": STAGED}
    expected["character"]["presentation_pose_hz"] = 12
    expected["character"]["clip_hitstop"] = {"at_seconds": .25, "duration_ticks": 6}
    assert saved == expected
    saved_sha = sha(project)
    assert all(sha(p) == h for p, h in inputs.items()) and sha(shino) == SHINO

    # Direct runtime and two explicit test-only controls on the same saved
    # lineage. Never claim controls were authored by the editor operator.
    direct = cue(run_capture(base / "direct", room, "--smoke-project-headless", project, env=env), 24)
    controls = []
    descriptor_evidence = base / "generated-descriptor-evidence"
    descriptor_evidence.mkdir(mode=0o700)
    for label, cadence, marker in (("continuous", 0, True), ("no-cue", 12, False)):
        value = copy.deepcopy(saved)
        value["character"]["presentation_pose_hz"] = cadence
        if not marker:
            del value["character"]["clip_hitstop"]
        p = project.with_name("control-" + label + ".project.json")
        assert not p.exists()
        write(p, value)
        log = run_capture(base / ("control-" + label), room, "--smoke-project-headless", p, env=env)
        if marker:
            controls.append(cue(log, 120))
        else:
            assert not SUMMARY.findall(log) and "GPU smoke test submitted 132 frames" in log
        p.rename(descriptor_evidence / p.name)
    # Preserve existing signed loader negative cases, from the actual saved
    # source. Rehashed fixture descriptors are test-only and never exported.
    negatives = []
    for phase, duration in ((0, 6), (1, 6), (.25, 0), (.25, 31), (.25, 1.5)):
        invalid = copy.deepcopy(saved)
        invalid["character"]["clip_hitstop"] = {"at_seconds": phase, "duration_ticks": duration}
        p = project.with_name("invalid-marker.project.json")
        assert not p.exists()
        write(p, invalid)
        log = run_capture(base / ("invalid-marker-" + str(len(negatives))), room,
                          "--check-project", p, env=env, expected=1)
        assert "clip_hitstop" in log
        negatives.append([phase, duration])
        p.rename(descriptor_evidence / ("invalid-marker-" + str(len(negatives)-1) + ".project.json"))
    assert tree(root) == after
    out = base / "game"
    meta = json.loads((out / "bundle.json").read_bytes())
    files = {x["path"]: x["sha256"] for x in meta["files"]}
    assert len(files) == len(meta["files"]) and not meta.get("purpose")
    if from_import:
        assert sum(Path(k).name == STAGED_NAME and v == STAGED for k,v in files.items()) == 1
        assert not any(Path(k).name in ("converted-existing-clip.glb", "shino_arm_motion_receipt.json") for k in files)

    assert all(sha(local(out, k)) == v for k, v in files.items())
    hidden = root.rename(base / "source-hidden")
    relocated = out.rename(base / "relocated game")
    assert not root.exists()
    packaged = relocated / "bin" / ("fate_native_room" + player.suffix)
    assert sha(packaged) == sha(player)
    other = base / "unrelated-cwd"
    other.mkdir()
    previous = Path.cwd()
    try:
        os.chdir(other)
        run_capture(base / "bundle", packaged, "--check-bundle", env=env)
        packed = cue(run_capture(base / "relocated", packaged, "--smoke-bundle-headless", env=env), 24)
    finally:
        os.chdir(previous)
    assert packed == direct == finite
    assert sha(local(relocated, meta["project"])) == saved_sha
    assert tree(hidden) == after and all(sha(local(relocated, k)) == v for k, v in files.items())
    assert all(sha(p) == h for p, h in inputs.items()) and sha(shino) == SHINO
    result = {
        "scene_clip_fixture_setup_not_ui": not from_import, "actual_sdl_browse_stage_bind": from_import,
        "actual_sdl_scrub_cadence_marker_save": True,
        "saved_project_sha256": saved_sha, "inventory_sha256": pin,
        "finite_play_direct_relocated": finite, "continuous_control": controls[0],
        "no_cue_control": True, "invalid_marker_refusals": negatives, "source_hidden": True,
        "generated_descriptor_sha256": {p.name: sha(p) for p in sorted(descriptor_evidence.iterdir())}, "bundle_files": len(files),
        "player_sha256": sha(packaged),
        "raw_log_sha256": {p.name: sha(p) for p in sorted(base.glob("*.stdout")) + sorted(base.glob("*.stderr"))},
        "world_camera_trace_verified": False, "physical_os_window": False,
        "live_interactive_stop": False, "art_accepted": False,
    }
    if from_import:
        result.update(converted_glb_sha256=CONVERTED, prior_native_v1_sha256=MOTION,
                      actual_staged_native_v1_sha256=STAGED, unbound_initial_project=True,
                      actual_selected_first_pose_prepublication=True, staged_only_bundle_motion=True)
    write(base / "receipt.json", result)
    print(json.dumps(result, sort_keys=True))


if __name__ == "__main__":
    assert len(sys.argv) == 5 or (len(sys.argv) == 6 and sys.argv[-1] == "--from-import")
    from_import = len(sys.argv) == 6
    room, player, repo, shino = (Path(p).resolve(strict=True) for p in sys.argv[1:5])
    base = Path(tempfile.mkdtemp(prefix="fate-scene-motion-import-operator-" if from_import else "fate-scene-motion-operator-")).resolve()
    # Preserve exact actual logs, generated saved source and output for scoped
    # evidence review. No automatic broad cleanup of other fixtures.
    try:
        run(room, player, repo, shino, base, from_import)
    except BaseException:
        print(f"Retained motion operator failure fixture: {base}", flush=True)
        raise
    print(f"Retained motion operator evidence: {base}", flush=True)
