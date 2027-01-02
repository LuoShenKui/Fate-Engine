"""Same disposable public composition; real SDL operator, finite Play/return, export.
The existing composed author-only driver creates the initial fixture by API,
not by UI. No physical window or artist/private asset is part of this test.
"""
import copy
import math
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import select
import time

from native_composed_editor_game_test import actions, sha, staged, tree
from native_character_revision_test import glb_variant
from native_saved_project_fork_test import stage as stage_layout_author


def run_capture(log, *args, env=None, timeout=300, expected=0):
    # Preserve every actual child's raw streams rather than clipping a failure.
    try:
        r = subprocess.run([str(p) for p in args], capture_output=True, env=env, timeout=timeout)
    except subprocess.TimeoutExpired as e:
        log.with_suffix(".stdout").write_bytes(e.stdout or b"")
        log.with_suffix(".stderr").write_bytes(e.stderr or b"")
        # subprocess.run owns/waits its direct child on timeout. This does not
        # prove every descendant reaped: preserve fixture and abort subsequent
        # work without broad process cleanup.
        raise
    log.with_suffix(".stdout").write_bytes(r.stdout)
    log.with_suffix(".stderr").write_bytes(r.stderr)
    assert r.returncode == expected, (r.returncode, str(log), r.stdout[-4000:], r.stderr[-4000:])
    return (r.stdout + r.stderr).decode("utf-8", errors="replace")


def pin_inventory(base, root):
    # All inputs to the test-only CLI are generated and quiescent. Marker and
    # exact hash cover the bounded source tree, not any user-provided path.
    rows = []
    for p in sorted(root.rglob("*")):
        assert not p.is_symlink() and (p.is_file() or p.is_dir())
        if p.is_file():
            st = p.stat()
            assert st.st_nlink == 1 and 0 < st.st_size <= 8 * 1024 * 1024
            rows.append({"path": p.relative_to(root).as_posix(), "size": st.st_size, "sha256": sha(p)})
    assert 0 < len(rows) <= 256 and sum(x["size"] for x in rows) <= 32 * 1024 * 1024
    marker = base / ".operator-inventory.json"
    marker.write_text(json.dumps({"schema": "fate.composed-editor-operator-fixture.v1", "files": rows}, sort_keys=True) + "\n")
    return sha(marker)


def reject_repointed_recipe(room, root, env, logs, environment_revision=False, static_prop_group=False, static_prop_layout=False, paired_mood=False):
    # Separate generated test-only sibling; marker itself is legitimately
    # repinned to prove descriptor confinement, not merely stale-pin refusal.
    wrong = Path(tempfile.mkdtemp(prefix="fate-composed-operator-")).resolve()
    wrong_root = wrong / "source"
    shutil.copytree(root, wrong_root)
    (wrong / ".operator-fixture").write_bytes(b"FATE_COMPOSED_EDITOR_OPERATOR_DISPOSABLE_V1\n")
    project = wrong_root / "native/fixtures/navigation.project.json"
    doc = json.loads(project.read_bytes())
    outside = wrong / "outside-recipe.json"
    outside.write_bytes((project.parent / doc["recipe"]).read_bytes())
    doc["recipe"] = str(outside)
    project.write_text(json.dumps(doc))
    pin = pin_inventory(wrong, wrong_root)
    before = tree(wrong)
    out = run_capture(logs / "repointed-recipe", room, "--smoke-test-composed-editor-operator",
                      wrong, pin, *(["--environment-revision"] if environment_revision else ["--static-prop-group"] if static_prop_group else ["--static-prop-layout"] if static_prop_layout else ["--paired-mood-fidelity"] if paired_mood else []),
                      env=env, expected=1, timeout=30)
    assert "Generated Project descriptor must name exact fixture Recipe" in out
    assert tree(wrong) == before and not (wrong / "game").exists()
    # Preserve even the expected-rejection fixture and record its ownership.
    print(f"Retained generated repointed-recipe rejection fixture: {wrong}", flush=True)
    return sha(project)


def process_identity(pid):
    raw = Path(f"/proc/{pid}/stat").read_text()
    fields = raw[raw.rfind(")") + 2:].split()
    exe = Path(f"/proc/{pid}/exe").stat()
    return (int(fields[1]), int(fields[19]), exe.st_dev, exe.st_ino)


def run_active_stop(base, room, inventory_pin, env):
    # Private fixture/raw logs retained even for malformed/absent handshake,
    # timeout or a process that cannot yet be independently shown reaped.
    log = base / "operator"
    stdout, stderr = log.with_suffix(".stdout"), log.with_suffix(".stderr")
    world = room.with_name("fate_world_kernel").stat()
    proc = None
    pidfd = None
    try:
        with stdout.open("xb") as out, stderr.open("xb") as err:
            proc = subprocess.Popen([str(room), "--smoke-test-composed-editor-operator",
                                     str(base), inventory_pin, "--active-stop"],
                                    stdin=subprocess.PIPE, stdout=out, stderr=err, env=env)
            host = process_identity(proc.pid)
            room_stat = room.stat()
            assert host[0] == os.getpid() and host[2:] == (room_stat.st_dev, room_stat.st_ino)
            deadline = time.monotonic() + 180
            with stdout.open("rb") as observed:
                prefix = b"ComposedOperatorActiveStopReady,"
                data = b""
                rows = []
                while not rows:
                    assert proc.poll() is None and time.monotonic() < deadline
                    data += observed.read(65536)
                    assert len(data) <= 8 * 1024 * 1024
                    rows = [line for line in data.splitlines(keepends=True)
                            if line.startswith(prefix) and line.endswith(b"\n")]
                    time.sleep(.005)
            # The private native WorldKernel already owns the actual SDL
            # process. Its value-only PID is a locator, not proof or authority.
            # Independently observe the exact live direct child, pinned
            # installed executable inode, starttime and pidfd. No proc child
            # scan/fallback, which is unavailable on some real Linux hosts.
            assert len(rows) == 1
            fields = rows[0].rstrip(b"\n").split(b",")
            assert len(fields) == 3 and fields[1] == b"4" and fields[2].isdigit()
            kernel_pid = int(fields[2])
            assert 1 < kernel_pid <= 2**31-1 and kernel_pid != proc.pid
            kernel = process_identity(kernel_pid)
            assert kernel[0] == proc.pid and kernel[2:] == (world.st_dev, world.st_ino)
            pidfd = os.pidfd_open(kernel_pid)
            assert process_identity(proc.pid) == host and process_identity(kernel_pid) == kernel
            proc.stdin.write(b"STOP\n")
            proc.stdin.flush()
            proc.stdin.close()
            # The runtime's return marker precedes editor reopen/export.
            # Verify actual kernel exit/reap before parent process exits,
            # not just that the child was orphaned and later adopted.
            deadline = time.monotonic() + 30
            poller = select.poll();poller.register(pidfd, select.POLLIN)
            while True:
                assert proc.poll() is None and time.monotonic() < deadline
                if poller.poll(1):
                    try:
                        current = process_identity(kernel_pid)
                        gone = current[1] != kernel[1]
                    except (FileNotFoundError, ProcessLookupError):
                        gone = not Path(f"/proc/{kernel_pid}/stat").exists()
                    if gone:
                        break
                time.sleep(.002)
            assert proc.wait(timeout=180) == 0
        output = (stdout.read_bytes() + stderr.read_bytes()).decode("utf-8", errors="replace")
        rows = [l.split(",") for l in output.splitlines() if l.startswith("ComposedOperatorActiveStopClosed,")]
        assert len(rows) == 1 and rows[0][1:4] == ["Vulkan", "4", "4"]
        assert len(rows[0][4]) == 64 and all(c in "0123456789abcdef" for c in rows[0][4])
        return output, {"backend": "Vulkan", "completed_frames": 4, "completed_world_steps": 4,
                        "preview_digest": rows[0][4], "actual_kernel_pid_start_exe_observed": True,
                        "actual_kernel_reaped_while_editor_alive": True, "physical_os_window": False}
    finally:
        if pidfd is not None:
            os.close(pidfd)
        if proc is not None and proc.poll() is None:
            if proc.stdin and not proc.stdin.closed:
                proc.stdin.close()
            try:
                proc.wait(timeout=5)
            except subprocess.TimeoutExpired:
                pass
        # Never force-kill the runtime or process group. Unresolved child
        # means the test fails and its disposable fixture stays intact.


def localize_bound_scene(project, root):
    # Only reviewed environment / group modes localize original exact deps.
    # Prior ordinary/active-Stop fixture bytes remain unchanged.
    folder = project.parent
    doc = json.loads(project.read_bytes())
    shutil.copyfile(root/"style/profiles/anime/programmable-cel-v1.json", folder/"ramp.json")
    doc["anime_ramp_profile"] = "ramp.json"
    project.write_text(json.dumps(doc))
    lock = folder/doc["brick_lockfile"]
    ld = json.loads(lock.read_bytes())
    assert len(ld["packages"]) == 1
    door = ld["packages"][0]
    assert door["source"]["uri"] == "file://../../systems/brick/packages/door"
    shutil.copytree(root/"systems/brick/packages/door", folder/"door")
    assert door["checksum"] == "sha256:"+sha(folder/"door/manifest.json")
    door["source"]["uri"] = "file://door"
    lock.write_text(json.dumps(ld))
    return folder


def prepare_environment(project, root):
    folder=localize_bound_scene(project,root)
    # Exactly one distant tile, x=3..6,z=6..9. The original quarter-floor
    # and central-gap runtime probes, player lane, and prop remain unchanged.
    old = folder/"navigation_ring.glb"
    original = json.loads((folder/"navigation.asset.json").read_bytes())
    assert original["runtime"]["sha256"] == sha(old)
    def paint(j):
        assert len(j["nodes"]) == 9 and len(j["meshes"]) == 1 and "materials" not in j
        assert j["nodes"][0]["translation"] == [9,0,0] and j["nodes"][7] == {"mesh":0,"translation":[-6,0,6]}
        assert j["meshes"][0] == {"primitives":[{"attributes":{"POSITION":0},"indices":1}]}
        duplicate = copy.deepcopy(j["meshes"][0])
        duplicate["primitives"][0]["material"] = 0
        j["meshes"].append(duplicate)
        j["nodes"][7]["mesh"] = 1
        j["materials"] = [{"pbrMetallicRoughness":{"baseColorFactor":[.18,.48,.72,1]}}]
    candidate = folder/"candidate"
    candidate.mkdir()
    payload = candidate/"navigation_ring.glb"
    payload.write_bytes(glb_variant(old.read_bytes(),paint))
    manifest = candidate/"navigation.asset.json"
    original["asset"]["version"] = "0.1.1"
    original["runtime"]["sha256"] = sha(payload)
    manifest.write_text(json.dumps(original))
    return sha(old),sha(payload),sha(manifest)


def seed_group_source(project):
    # Separate explicit fixture setup after the actual old API seed.
    # Original transformed prop untouched. Add one different signed public
    # technical mesh payload (same indexed ring, authored opaque pigment).
    folder=project.parent
    doc=json.loads(project.read_bytes());recipe=folder/doc["recipe"]
    original=json.loads(recipe.read_bytes());rows=original["static_instances"]
    assert len(rows)==1 and rows[0]["id"]=="static-1"
    first=rows[0]
    original_manifest=folder/first["asset_manifest"]
    manifest=json.loads(original_manifest.read_bytes())
    old=original_manifest.parent/manifest["runtime"]["entry"]
    assert sha(old)==first["runtime_sha256"]==manifest["runtime"]["sha256"]
    secondary=folder/"props/secondary";secondary.mkdir()
    def paint(j):
        assert len(j["meshes"])==1 and "materials" not in j
        j["materials"]=[{"pbrMetallicRoughness":{"baseColorFactor":[.18,.48,.72,1]}}]
        for primitive in j["meshes"][0]["primitives"]:primitive["material"]=0
    payload=secondary/"navigation_ring.glb"
    payload.write_bytes(glb_variant(old.read_bytes(),paint))
    manifest["asset"]["id"]="fate.scene.navigation.ring.group-secondary-fixture"
    manifest["asset"]["name"]="Second group fixture ring"
    manifest["runtime"]["sha256"]=sha(payload)
    secondary_manifest=secondary/"navigation.asset.json"
    secondary_manifest.write_text(json.dumps(manifest))
    # Use exact float32 authored coordinates for independently expected
    # native output; all other first prop values remain byte/meaning exact.
    f32=lambda x:struct.unpack("<f",struct.pack("<f",x))[0]
    row=copy.deepcopy(first)
    row.update(id="static-2",asset_manifest="props/secondary/navigation.asset.json",
               runtime_sha256=sha(payload),position_meters=[2.125,first["position_meters"][1],8.75],
               uniform_scale=f32(.1))
    rows.append(row)
    recipe.write_text(json.dumps(original))
    return sha(original_manifest),sha(old),sha(secondary_manifest),sha(payload)


def prepare_layout_source(root,project,repo):
    # Public technical source A: independently staged actual cooked geometry,
    # no character or borrowed target path. Following explicit setup is not UI.
    author=root/"layout-author"
    ap=stage_layout_author(author,repo)
    doc=json.loads(ap.read_bytes());doc.pop("character");ap.write_text(json.dumps(doc))
    ar=author/doc["recipe"]
    data=json.loads(ar.read_bytes())
    first=data["static_instances"][0]
    f32=lambda x:struct.unpack("<f",struct.pack("<f",x))[0]
    first.update(id="static-1",position_meters=[0,0,0],yaw_degrees=89,uniform_scale=f32(.15))
    first.pop("collision_mode")
    ar.write_text(json.dumps(data))
    group=seed_group_source(ap)
    data=json.loads(ar.read_bytes())
    data["static_instances"][0].update(id="layout-source-a",asset_manifest="source-assets/alpha/navigation.asset.json")
    data["static_instances"][1].update(id="layout-source-b",asset_manifest="source-assets/beta/navigation.asset.json",
                                      position_meters=[1.875,0,0])
    # Distinct source relative paths. Target B explicitly reuses its existing
    # first matching asset, and fixture-installs only the second exact asset.
    (author/"source-assets").mkdir()
    (author/"props/secondary").rename(author/"source-assets/beta")
    (author/"props").rename(author/"source-assets/alpha")
    ar.write_text(json.dumps(data))
    target_beta=project.parent/"installed/beta"
    shutil.copytree(author/"source-assets/beta",target_beta)
    assert sha(project.parent/"props/navigation.asset.json")==group[0]
    assert sha(project.parent/"props/navigation_ring.glb")==group[1]
    assert sha(target_beta/"navigation.asset.json")==group[2] and sha(target_beta/"navigation_ring.glb")==group[3]
    return group,data["static_instances"]


def prepare_paired_mood(project, root, repo):
    """Local fixture-only prerequisite: one existing v1 base plus separately
    prepared unbound paired preset. Original rig, scene, Recipe and legacy
    ramp bytes remain unchanged; actual new binding must happen in Editor."""
    folder = localize_bound_scene(project, root)
    old_ramp = folder / "ramp.json"
    assert sha(old_ramp) == sha(repo / "style/profiles/anime/programmable-cel-v1.json")
    base = {"version": 1, "id": "composed-base-fixture", "label": "Existing composed Base",
            "ramp": old_ramp.name, "ramp_sha256": sha(old_ramp), "key_light": [0, .8, -.6],
            "features": {"outline": True, "eye": False, "hair": False, "face": False}}
    old_preset = folder / "composed-base.json"
    with old_preset.open("x") as stream:
        json.dump(base, stream, indent=2)
    document = json.loads(project.read_bytes())
    assert "fidelity" not in document and document["anime_ramp_profile"] == old_ramp.name
    document["fidelity"] = {"default": base["id"], "presets": [{"path": old_preset.name, "sha256": sha(old_preset)}]}
    project.write_text(json.dumps(document))
    # Actual previously authored street palette and stock actor palette.
    # Same legacy ramp pixels required by the old 132-frame smoke.
    sys.path.insert(0, str(repo / "native/tools"))
    from author_street_moods import SCENE_MOODS
    actor = json.loads((repo / "style/profiles/anime/native-fidelity/bishoujo.json").read_bytes())["actor_moods"]
    for mood, exposure in zip(actor, ([.65, .85, .55], [.8, .7, .6], [.55, .6, .7], [.75, .55, .9])):
        mood["exposure_linear"] = exposure
    new_ramp = folder / "paired-mood.ramp.json"
    assert not new_ramp.exists()
    shutil.copyfile(old_ramp, new_ramp)
    paired = copy.deepcopy(base)
    paired.update(id="paired-composed-fixture", label="Reviewed four paired moods",
                  ramp=new_ramp.name, ramp_sha256=sha(new_ramp), actor_moods=actor,
                  scene_moods=copy.deepcopy(SCENE_MOODS), actor_key_light=[0, .8, -.6], actor_key_space="world")
    candidate = folder / "paired-mood.json"
    with candidate.open("x") as stream:
        json.dump(paired, stream, indent=2)
    assert sha(old_ramp) == sha(new_ramp)
    return {name.name: sha(name) for name in (old_preset, old_ramp, candidate, new_ramp)}


def paired_gameplay(log, *, control):
    """Independent ordinary control vs resumed diagnostic: exact actual
    132 tick pose/physics/camera/Rust state sequence and old gameplay gates."""
    def one(prefix):
        rows = [line.split(",") for line in log.splitlines() if line.startswith(prefix + ",")]
        assert len(rows) == 1, rows
        return rows[0][1:]
    def digest(value):
        return len(value) == 64 and all(c in "0123456789abcdef" for c in value)
    jump = one("NativePairedMoodJump")
    assert len(jump) == 4 and 13 <= int(jump[0]) < 62 and jump[0] == jump[1] and digest(jump[2]) and float(jump[3]) > .3
    sequence = one("NativePairedMoodTrajectory")
    assert len(sequence) == 3 and sequence[:2] == ["132", "132"] and digest(sequence[2])
    assert log.count("GPU smoke test submitted 132 frames.") == 1
    motion = [line for line in log.splitlines() if line.startswith(("Native pose exposure:", "Player locomotion idle/move/air frames:"))]
    # Exact composed fixture uses the standalone marker clip, not a
    # locomotion adapter: the historical ordinary runtime emits neither
    # locomotion-only summary. Actual per-frame pose/motion/clock state
    # remains independently witnessed by the complete trajectory above.
    assert motion == [], motion
    for gate in ("GPU readback verified the GLB floor and open gap pixels.",
                 "GPU readback matched two Fate Anime Ramp bands and verified the outline toggle.",
                 "Closed and open door poses verified by GPU pixels and Jolt passage queries.",
                 "Player jumped, stopped at the closed door, then passed it after opening.",
                 "Perspective GPU readback verified the tracked player.",
                 "ozz-animation sampled, blended, and propagated the joint pose.",
                 "Recast/Detour found a route around the gap.",
                 "miniaudio produced a finite, nonzero stereo PCM mix.",
                 "Jolt collision probe settled on the floor."):
        assert log.count(gate) == 1, gate
    if control:
        assert not any(line.startswith(("NativePairedMoodAirborne,", "NativePairedMoodFrozen,", "NativePairedMoodLegacyRestored,", "Character mood: ", "Scene mood: ")) for line in log.splitlines())
    else:
        restored = one("NativePairedMoodLegacyRestored")
        assert len(restored) == 4 and restored[:2] == jump[:2] and digest(restored[2]) and restored[3] == jump[2]
    return {"jump": jump, "sequence": sequence, "motion": motion, "actions": actions(log)}


def paired_trace(log, pins):
    """Real SDL handler and independently causal readback evidence; the
    original 132 gameplay-frame counters remain separate and exact."""
    ids = ["sunny-afternoon", "sunset-backlight", "oppressive-overcast", "extreme-dramatic"]
    rows = [line.split(",") for line in log.splitlines() if line.startswith("NativePairedMoodAirborne,")]
    assert len(rows) == 6 and all(len(row) == 12 for row in rows), rows
    assert [row[3] for row in rows] == ["base-start", *ids, "base-return"]
    assert all(row[1] == pins["paired-mood.json"] and row[2] == pins["paired-mood.ramp.json"] for row in rows)
    def digest(value):
        return len(value) == 64 and all(c in "0123456789abcdef" for c in value)
    assert all(digest(row[4]) for row in rows)
    assert rows[0][9:] == rows[-1][9:] == ["-", "-", "-"]
    assert all(all(digest(value) for value in row[9:]) and row[11] == row[4] and
               len({row[4], row[9], row[10]}) == 3 for row in rows[1:5])
    # All 18 frame digests (six main/base and three causal/restored
    # controls for each actual mood) are independently compared below.
    assert sum(digest(row[4]) + sum(digest(value) for value in row[9:]) for row in rows) == 18
    assert rows[0][4] == rows[-1][4] and len({row[4] for row in rows[:-1]}) == 5
    assert rows[0][5:8] == rows[-1][5:8] == ["0", "0", "0"]
    assert all(int(row[5]) >= 16 and int(row[6]) >= 16 and int(row[7]) > 100 for row in rows[1:5])
    tick = rows[0][8]
    gameplay = paired_gameplay(log, control=False)
    assert tick == gameplay["jump"][1]
    assert tick.isdigit() and int(tick) > 0 and all(row[8] == tick for row in rows)
    assert [line for line in log.splitlines() if line.startswith("NativePairedMoodFrozen,")] == [
        f"NativePairedMoodFrozen,{gameplay['jump'][0]},{tick},18,5"]
    for prefix in ("Character mood: ", "Scene mood: "):
        assert [line.removeprefix(prefix) for line in log.splitlines() if line.startswith(prefix)] == [*ids, "base"]
    assert log.count("GPU smoke test submitted 132 frames.") == 1
    legacy = [line.split(",")[3] for line in log.splitlines() if line.startswith("NativePairedMoodLegacyRestored,")]
    assert len(legacy) == 1 and digest(legacy[0])
    return {"gameplay": gameplay, "legacy_restored_rgba_sha256": legacy[0], "frozen_tick": int(tick), "render_only_readbacks": 18, "actual_f7_events": 5,
            "rows": [{"id": row[3], "rgba_sha256": row[4], "actor_only_pixels": int(row[5]),
                      "world_only_pixels": int(row[6]), "changed_from_base": int(row[7]),
                      "actor_base_rgba_sha256": row[9] if row[9] != "-" else None,
                      "world_base_rgba_sha256": row[10] if row[10] != "-" else None,
                      "restored_full_rgba_sha256": row[11] if row[11] != "-" else None} for row in rows]}


def run(driver, room, player, repo, base, active_stop=False, environment_revision=False, static_prop_group=False, static_prop_layout=False, paired_mood=False):
    token = base / ".operator-fixture"
    token.write_bytes(b"FATE_COMPOSED_EDITOR_OPERATOR_DISPOSABLE_V1\n")
    root = base / "source"
    root.mkdir()
    project, assets = staged(root, repo, [])
    assert assets[0][1] != assets[1][1]
    environment = prepare_environment(project, root) if environment_revision else None
    if static_prop_group or static_prop_layout:localize_bound_scene(project,root)
    paired_pins = prepare_paired_mood(project, root, repo) if paired_mood else None
    out = base / "game"
    # This setup is real native authoring API execution, not a mouse gesture.
    seed = run_capture(base / "seed", driver, project, root, out,
                       assets[0][0], assets[1][0], assets[0][1], assets[1][1],
                       "author-only")
    assert "CompositionSaved," in seed and not out.exists()
    group = seed_group_source(project) if static_prop_group else None
    layout_source = None
    if static_prop_layout:group,layout_source=prepare_layout_source(root,project,repo)
    before = tree(root)
    project_rel = project.relative_to(root)
    doc = json.loads(project.read_bytes())
    recipe = project.parent / doc["recipe"]
    recipe_rel = recipe.relative_to(root)
    old_recipe = json.loads(recipe.read_bytes())
    # Existing composed fixture serializes the prop into the Recipe. Independent
    # actual NativeEditSession::Open also rechecks exact identities and scale.
    initial_project_sha = sha(project)
    inventory_pin = pin_inventory(base, root)
    env = {k: v for k, v in os.environ.items() if not k.startswith(("FATE_NATIVE_SMOKE_", "FATE_NATIVE_QA_"))}
    if active_stop or environment_revision or static_prop_group or static_prop_layout or paired_mood:
        # This run is the explicit composed Stop fixture, never a blend with
        # inherited unrelated GPU, camera, actor-prep or audit probes.
        env = {k: v for k, v in env.items() if not k.startswith("FATE_NATIVE_")}
    env.pop("DISPLAY", None)
    env.pop("WAYLAND_DISPLAY", None)
    xdg = base / "xdg"
    xdg.mkdir(mode=0o700)
    env.update(FATE_NATIVE_RENDERER="vulkan", LP_NUM_THREADS="1", XDG_RUNTIME_DIR=str(xdg))
    if paired_mood:
        env["FATE_NATIVE_SMOKE_PAIRED_MOOD_PRESET_SHA256"] = paired_pins["paired-mood.json"]
    rejected_pin = reject_repointed_recipe(room, root, env, base, environment_revision, static_prop_group, static_prop_layout, paired_mood)
    stop_receipt = None
    if active_stop:
        operator, stop_receipt = run_active_stop(base, room, inventory_pin, env)
    else:
        operator = run_capture(base / "operator", room, "--smoke-test-composed-editor-operator",
                               base, inventory_pin, *(["--environment-revision"] if environment_revision else ["--static-prop-group"] if static_prop_group else ["--static-prop-layout"] if static_prop_layout else ["--paired-mood-fidelity"] if paired_mood else []), env=env, timeout=360)
    assert "ACTUAL_COMPOSED_EDITOR_OPERATOR" in operator
    rows = [l.split(",") for l in operator.splitlines() if l.startswith("ComposedOperatorFinitePlay,")]
    assert len(rows) == 1 and rows[0][1] == "Vulkan" and int(rows[0][2]) > 0
    # Only the unchanged full finite smoke carries the established scripted
    # route/trigger contract. The manual second Play has a separate Stop receipt.
    finite_log = operator.split("ComposedOperatorFinitePlay,", 1)[0] if (active_stop or paired_mood) else operator
    play_edges = actions(finite_log)
    after = tree(root)
    changed = {k for k in before if before[k] != after.get(k)}
    added = set(after) - set(before)
    expected_changed = {recipe_rel.as_posix()}
    environment_receipt = None
    paired_receipt = None
    if paired_mood:
        expected_changed.add(project_rel.as_posix())
        expected_doc = copy.deepcopy(doc)
        expected_doc["fidelity"]["presets"].append({"path": "paired-mood.json", "sha256": paired_pins["paired-mood.json"]})
        expected_doc["fidelity"]["default"] = "paired-composed-fixture"
        assert json.loads(project.read_bytes()) == expected_doc and sha(project) != initial_project_sha
        assert int(rows[0][2]) == 132
        assert [line for line in operator.splitlines() if line.startswith("ComposedOperatorPairedMood,")] == [
            f"ComposedOperatorPairedMood,{paired_pins['paired-mood.json']},{paired_pins['paired-mood.ramp.json']},5"]
        assert operator.count("ComposedOperatorPairedAirborneBegin\n") == 1
        causal_log = operator.split("ComposedOperatorPairedAirborneBegin\n", 1)[1]
        assert "ComposedOperatorPairedAirborneClosed,Vulkan,132" in causal_log
        control = paired_gameplay(finite_log, control=True)
        causal = paired_trace(causal_log, paired_pins)
        assert causal["gameplay"] == control
        paired_receipt = {"pins": paired_pins, "ordinary_control": control, "editor_play": causal}
    if environment_revision:
        expected_changed.add(project_rel.as_posix())
        expected_doc = copy.deepcopy(doc)
        expected_doc["asset_manifest"] = "candidate/navigation.asset.json"
        assert json.loads(project.read_bytes()) == expected_doc and sha(project) != initial_project_sha
        env_rows = [l.split(",") for l in operator.splitlines() if l.startswith("ComposedOperatorEnvironment,")]
        assert len(env_rows) == 1 and len(env_rows[0]) == 6 and tuple(env_rows[0][1:4]) == environment
        assert int(env_rows[0][4]) > 100 and int(env_rows[0][5]) >= 16
        previous = base/"world-previous-environment.json"
        prior = [l.split(",") for l in operator.splitlines() if l.startswith("ComposedOperatorPreviousCheckpointRefused,")]
        assert prior == [["ComposedOperatorPreviousCheckpointRefused",sha(previous)]]
        environment_receipt = {"old_runtime_sha256":environment[0],"new_runtime_sha256":environment[1],
            "new_manifest_sha256":environment[2],"changed_pixels":int(env_rows[0][4]),"known_pigment_pixels":int(env_rows[0][5]),
            "previous_checkpoint_sha256":sha(previous),"previous_checkpoint_refused_before_prop_edit":True}
    elif not paired_mood:
        assert sha(project) == initial_project_sha
    assert changed == expected_changed and not added, (changed, added)
    saved_recipe = json.loads(recipe.read_bytes())
    group_receipt=None
    if static_prop_group or static_prop_layout:
        assert int(rows[0][2])==132
        expected_recipe=copy.deepcopy(old_recipe)
        assert len(expected_recipe["static_instances"])==(1 if static_prop_layout else 2)
        if static_prop_layout:
            # Independent exact source A authored relative rows + explicit B
            # anchor, using target-local mapping (no marker path in Recipe).
            f32=lambda x:struct.unpack("<f",struct.pack("<f",x))[0]
            for i,row in enumerate(layout_source):
                copy_row=copy.deepcopy(row)
                copy_row["id"]="static-"+str(i+2)
                copy_row["asset_manifest"]=("props/navigation.asset.json","installed/beta/navigation.asset.json")[i]
                copy_row["position_meters"]=[f32(x+y) for x,y in zip(row["position_meters"],(4.25,f32(.15),8.75))]
                expected_recipe["static_instances"].append(copy_row)
        else:
            for i,row in enumerate(old_recipe["static_instances"]):
                copy_row=copy.deepcopy(row)
                copy_row["id"]="static-"+str(i+3)
                copy_row["position_meters"][0]+=4
                expected_recipe["static_instances"].append(copy_row)
        assert saved_recipe==expected_recipe,"Only the exact two translated group copies may be saved."
        group_rows=[l.split(",") for l in operator.splitlines() if l.startswith("ComposedOperatorStaticLayout," if static_prop_layout else "ComposedOperatorStaticGroup,")]
        assert len(group_rows)==1 and len(group_rows[0])==5
        changed_pixels,known,before_indices,after_indices=map(int,group_rows[0][1:])
        assert changed_pixels>100 and known>=16 and after_indices-before_indices==96
        ground=[l.split(",") for l in operator.splitlines() if l.startswith("ComposedOperatorLayoutGround," if static_prop_layout else "ComposedOperatorGroupGround,")]
        assert len(ground)==2 and all(len(row)==5 for row in ground)
        for row,y in zip(ground,(0,.15)):
            assert math.isclose(float(row[1]),y,abs_tol=.0001) and int(row[4])>0
            assert all(math.isclose(float(x),y,abs_tol=.002) for x in row[2:4])
        previous=base/("world-previous-layout.json" if static_prop_layout else "world-previous-group.json")
        prior=[l.split(",") for l in operator.splitlines() if l.startswith("ComposedOperatorLayoutCheckpointRefused," if static_prop_layout else "ComposedOperatorGroupCheckpointRefused,")]
        assert prior==[["ComposedOperatorLayoutCheckpointRefused" if static_prop_layout else "ComposedOperatorGroupCheckpointRefused",sha(previous)]]
        group_receipt={"changed_pixels":changed_pixels,"known_pigment_pixels":known,
                       "before_collision_indices":before_indices,"after_collision_indices":after_indices,
                       "actual_ground_rays_m":[[float(r[2]),float(r[3])] for r in ground],
                       "actual_recast_route_point_counts":[int(r[4]) for r in ground],
                       "previous_checkpoint_sha256":sha(previous),"previous_checkpoint_refused":True,
                       "prop_asset1_manifest_sha256":group[0],"prop_asset1_runtime_sha256":group[1],
                       "prop_asset2_manifest_sha256":group[2],"prop_asset2_runtime_sha256":group[3]}
        if static_prop_layout:
            marker=base/"composed-arrangement.fate-prop-layout.json"
            source_rows=[l.split(",") for l in operator.splitlines() if l.startswith("ComposedOperatorLayoutSource,")]
            assert source_rows==[["ComposedOperatorLayoutSource",sha(marker),group[1],group[3]]]
            layout=json.loads(marker.read_bytes())
            assert layout["schema"]=="fate.local.static-prop-layout.v1" and layout["unsigned"] and not layout["stageable"]
            assert len(layout["rows"])==2 and len(layout["asset_slots"])==2
            assert [r["offset_meters"] for r in layout["rows"]]==[[0,0,0],[1.875,0,0]]
            assert [s["manifest_sha256"] for s in layout["asset_slots"]]==[group[0],group[2]]
            assert [s["runtime_sha256"] for s in layout["asset_slots"]]==[group[1],group[3]]
            group_receipt["external_layout_sha256"]=sha(marker)
            group_receipt["actual_source_a_unchanged"]=True
    else:
        assert len(old_recipe["static_instances"]) == len(saved_recipe["static_instances"]) == 1
        assert math.isclose(old_recipe["static_instances"][0]["uniform_scale"], .15, abs_tol=1e-7)
        assert math.isclose(saved_recipe["static_instances"][0]["uniform_scale"], .14, abs_tol=1e-7)
        expected_recipe = copy.deepcopy(old_recipe)
        expected_recipe["static_instances"][0]["uniform_scale"] = saved_recipe["static_instances"][0]["uniform_scale"]
        assert saved_recipe == expected_recipe, "Only the actual UI prop scale may change."
    assert (out / "bundle.json").is_file()
    meta = json.loads((out / "bundle.json").read_bytes())
    bundles = {x["path"]: x["sha256"] for x in meta["files"]}
    assert len(bundles) == len(meta["files"]) and not meta.get("purpose")
    assert all(sha(out / k) == v for k, v in bundles.items())
    if environment_revision:
        folder = Path("project")/project_rel.parent
        assert bundles[(folder/"candidate/navigation.asset.json").as_posix()] == environment[2]
        assert bundles[(folder/"candidate/navigation_ring.glb").as_posix()] == environment[1]
        assert (folder/"navigation.asset.json").as_posix() not in bundles and (folder/"navigation_ring.glb").as_posix() not in bundles
        assert bundles[(folder/"props/navigation_ring.glb").as_posix()] == environment[0]
    if static_prop_group:
        folder=Path("project")/project_rel.parent/"props"
        expected_assets={str(folder/"navigation.asset.json"):group[0],
                         str(folder/"navigation_ring.glb"):group[1],
                         str(folder/"secondary/navigation.asset.json"):group[2],
                         str(folder/"secondary/navigation_ring.glb"):group[3]}
        assert {path:digest for path,digest in bundles.items() if path.startswith(folder.as_posix()+"/")}==expected_assets
        assert all(sum(row["asset_manifest"]==name for row in saved_recipe["static_instances"])==2
                   for name in ("props/navigation.asset.json","props/secondary/navigation.asset.json"))
        group_receipt["unique_prop_dependency_files"]=len(expected_assets)
    if static_prop_layout:
        folder=Path("project")/project_rel.parent
        expected_assets={(folder/"props/navigation.asset.json").as_posix():group[0],
                         (folder/"props/navigation_ring.glb").as_posix():group[1],
                         (folder/"installed/beta/navigation.asset.json").as_posix():group[2],
                         (folder/"installed/beta/navigation_ring.glb").as_posix():group[3]}
        assert {path:digest for path,digest in bundles.items() if path.startswith((folder/"props").as_posix()+"/")
                or path.startswith((folder/"installed").as_posix()+"/")}==expected_assets
        assert sum(row["asset_manifest"]=="props/navigation.asset.json" for row in saved_recipe["static_instances"])==2
        assert not any(path.startswith("project/layout-author/") or path.endswith(".fate-prop-layout.json") for path in bundles)
        assert sha(base/"composed-arrangement.fate-prop-layout.json")==group_receipt["external_layout_sha256"]
        group_receipt["unique_prop_dependency_files"]=len(expected_assets)
        group_receipt["layout_marker_and_source_a_excluded"]=True
    if paired_mood:
        folder = Path("project") / project_rel.parent
        for name, digest in paired_pins.items():
            assert bundles[(folder / name).as_posix()] == digest and sha(out / folder / name) == digest
        # Exact locally referenced old/new preset and ramp inventory only;
        # no unbound upstream ramp location or extra preset library.
        assert {path: digest for path, digest in bundles.items()
                if Path(path).name in paired_pins} == {(folder / name).as_posix(): digest for name, digest in paired_pins.items()}
        assert "project/style/profiles/anime/programmable-cel-v1.json" not in bundles
        paired_receipt["exact_local_profile_dependencies"] = len(paired_pins)
        # Separate explicit wrong pin and non-smoke scope negative. They must
        # refuse before a product graphics loop, without changing bound files.
        bad_env = dict(env, FATE_NATIVE_SMOKE_PAIRED_MOOD_PRESET_SHA256="0" * 64)
        bad = run_capture(base / "paired-wrong-pin", room, "--smoke-project-headless", project, env=bad_env, expected=1, timeout=60)
        wrong_scope = run_capture(base / "paired-wrong-scope", room, "--view-project", project, env=env, expected=1, timeout=60)
        assert all("Paired mood smoke requires the exact selected paired preset pin" in log
                   and "NativePairedMoodAirborne," not in log and "GPU smoke test submitted" not in log
                   for log in (bad, wrong_scope)) and tree(root) == after
        paired_receipt["wrong_pin_and_non_smoke_refused"] = True
    # This direct runtime is separate from the finite editor Play, and uses
    # the same exact saved project after real UI Save/Export.
    if paired_mood:
        control_env = dict(env, FATE_NATIVE_SMOKE_PAIRED_MOOD_CONTROL="1")
        direct_control = run_capture(base / "direct-control", room, "--smoke-project-headless", project, env=control_env)
        assert paired_gameplay(direct_control, control=True) == paired_receipt["ordinary_control"]
    direct = run_capture(base / "direct", room, "--smoke-project-headless", project, env=env)
    assert actions(direct) == play_edges
    if paired_mood:
        paired_receipt["direct"] = paired_trace(direct, paired_pins)
        assert paired_receipt["direct"] == paired_receipt["editor_play"]
    snap1 = base / "world-direct.json"
    assert "restored a disk snapshot in a new process" in run_capture(base / "save-direct", room, "--check-save", project, snap1)
    hidden = root.rename(base / "source-hidden")
    relocated = out.rename(base / "relocated game")
    assert not root.exists()
    packaged = relocated / "bin" / ("fate_native_room" + player.suffix)
    assert sha(packaged) == sha(player)
    run_capture(base / "bundle", packaged, "--check-bundle", env=env)
    if paired_mood:
        packed_control = run_capture(base / "relocated-control", packaged, "--smoke-bundle-headless", env=control_env)
        assert paired_gameplay(packed_control, control=True) == paired_receipt["ordinary_control"]
    packed = run_capture(base / "relocated", packaged, "--smoke-bundle-headless", env=env)
    assert actions(packed) == play_edges
    if paired_mood:
        paired_receipt["relocated"] = paired_trace(packed, paired_pins)
        assert paired_receipt["relocated"] == paired_receipt["editor_play"]
    cold_project = relocated / meta["project"]
    assert cold_project.read_bytes() == (hidden / project_rel).read_bytes()
    assert (cold_project.parent / doc["recipe"]).read_bytes() == (hidden / recipe_rel).read_bytes()
    snap2 = base / "world-relocated.json"
    assert "restored a disk snapshot in a new process" in run_capture(base / "save-relocated", room, "--check-save", cold_project, snap2)
    layout = json.loads(snap1.read_bytes())["layout_sha256"]
    assert json.loads(snap2.read_bytes())["layout_sha256"] == layout
    assert tree(hidden) == after and all(sha(relocated / k) == v for k, v in bundles.items())
    result = {
        "public_api_seed_not_ui": True,
        "actual_sdl_operator": True,
        "repointed_recipe_refused_before_mutable_open": rejected_pin,
        "generated_input_inventory_sha256": inventory_pin,
        "finite_production_play": {"backend": rows[0][1], "frames": int(rows[0][2])},
        "source_hidden": True,
        "actual_play_direct_relocated_actions": play_edges,
        "saved_project_sha256": sha(cold_project),
        "saved_recipe_sha256": sha(cold_project.parent / doc["recipe"]),
        "package_file_count": len(bundles),
        "runtime_sha256": sha(packaged),
        "world_layout_sha256": layout,
        "raw_log_sha256": {p.name: sha(p) for p in sorted(base.glob("*.stdout")) + sorted(base.glob("*.stderr"))},
        "physical_os_window": False,
        "art_accepted": False,
    }
    if paired_mood:
        result["paired_mood_fidelity"] = paired_receipt
    if active_stop:
        result["active_preview_stop"] = stop_receipt
    if static_prop_group:
        assert json.loads((base/"world-previous-group.json").read_bytes())["layout_sha256"]!=layout
        result["static_prop_group"]=group_receipt
    if static_prop_layout:
        assert json.loads((base/"world-previous-layout.json").read_bytes())["layout_sha256"]!=layout
        assert sha(base/"composed-arrangement.fate-prop-layout.json")==group_receipt["external_layout_sha256"]
        result["static_prop_layout"]=group_receipt
    if environment_revision:
        assert json.loads((base/"world-previous-environment.json").read_bytes())["layout_sha256"] != layout
        result["environment_revision"] = environment_receipt
    (base / "receipt.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, sort_keys=True))


if __name__ == "__main__":
    assert len(sys.argv) == 5 or (len(sys.argv) == 6 and sys.argv[5] in ("--active-stop","--environment-revision","--static-prop-group","--static-prop-layout","--paired-mood-fidelity"))
    driver, room, player, repo = (Path(p).resolve(strict=True) for p in sys.argv[1:5])
    base = Path(tempfile.mkdtemp(prefix="fate-composed-operator-")).resolve()
    try:
        run(driver, room, player, repo, base, active_stop=sys.argv[5:] == ["--active-stop"], environment_revision=sys.argv[5:] == ["--environment-revision"], static_prop_group=sys.argv[5:] == ["--static-prop-group"], static_prop_layout=sys.argv[5:] == ["--static-prop-layout"], paired_mood=sys.argv[5:] == ["--paired-mood-fidelity"])
    except BaseException:
        print(f"Retained generated failed operator fixture: {base}", file=sys.stderr)
        raise
    else:
        # All successful and failed generated raw logs, source-hidden tree,
        # package, snapshots and receipt remain under this private base for
        # independently checked archival custody. Never broadly delete.
        print(f"Retained generated successful operator fixture: {base}", flush=True)
