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
import subprocess
import sys
import tempfile

from native_composed_editor_game_test import actions, sha, staged, tree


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


def reject_repointed_recipe(room, root, env, logs):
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
                      wrong, pin, env=env, expected=1, timeout=30)
    assert "Generated Project descriptor must name exact fixture Recipe" in out
    assert tree(wrong) == before and not (wrong / "game").exists()
    # Preserve even the expected-rejection fixture and record its ownership.
    print(f"Retained generated repointed-recipe rejection fixture: {wrong}", flush=True)
    return sha(project)


def run(driver, room, player, repo, base):
    token = base / ".operator-fixture"
    token.write_bytes(b"FATE_COMPOSED_EDITOR_OPERATOR_DISPOSABLE_V1\n")
    root = base / "source"
    root.mkdir()
    project, assets = staged(root, repo, [])
    assert assets[0][1] != assets[1][1]
    out = base / "game"
    # This setup is real native authoring API execution, not a mouse gesture.
    seed = run_capture(base / "seed", driver, project, root, out,
                       assets[0][0], assets[1][0], assets[0][1], assets[1][1],
                       "author-only")
    assert "CompositionSaved," in seed and not out.exists()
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
    env.pop("DISPLAY", None)
    env.pop("WAYLAND_DISPLAY", None)
    xdg = base / "xdg"
    xdg.mkdir(mode=0o700)
    env.update(FATE_NATIVE_RENDERER="vulkan", LP_NUM_THREADS="1", XDG_RUNTIME_DIR=str(xdg))
    rejected_pin = reject_repointed_recipe(room, root, env, base)
    operator = run_capture(base / "operator", room, "--smoke-test-composed-editor-operator",
                           base, inventory_pin, env=env, timeout=360)
    assert "ACTUAL_COMPOSED_EDITOR_OPERATOR" in operator
    rows = [l.split(",") for l in operator.splitlines() if l.startswith("ComposedOperatorFinitePlay,")]
    assert len(rows) == 1 and rows[0][1] == "Vulkan" and int(rows[0][2]) > 0
    play_edges = actions(operator)
    after = tree(root)
    changed = {k for k in before if before[k] != after.get(k)}
    added = set(after) - set(before)
    assert changed == {recipe_rel.as_posix()} and not added, (changed, added)
    assert sha(project) == initial_project_sha
    saved_recipe = json.loads(recipe.read_bytes())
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
    # This direct runtime is separate from the finite editor Play, and uses
    # the same exact saved project after real UI Save/Export.
    direct = run_capture(base / "direct", room, "--smoke-project-headless", project, env=env)
    assert actions(direct) == play_edges
    snap1 = base / "world-direct.json"
    assert "restored a disk snapshot in a new process" in run_capture(base / "save-direct", room, "--check-save", project, snap1)
    hidden = root.rename(base / "source-hidden")
    relocated = out.rename(base / "relocated game")
    assert not root.exists()
    packaged = relocated / "bin" / ("fate_native_room" + player.suffix)
    assert sha(packaged) == sha(player)
    run_capture(base / "bundle", packaged, "--check-bundle", env=env)
    packed = run_capture(base / "relocated", packaged, "--smoke-bundle-headless", env=env)
    assert actions(packed) == play_edges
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
    (base / "receipt.json").write_text(json.dumps(result, indent=2) + "\n")
    print(json.dumps(result, sort_keys=True))


if __name__ == "__main__":
    assert len(sys.argv) == 5
    driver, room, player, repo = (Path(p).resolve(strict=True) for p in sys.argv[1:])
    base = Path(tempfile.mkdtemp(prefix="fate-composed-operator-")).resolve()
    try:
        run(driver, room, player, repo, base)
    except BaseException:
        print(f"Retained generated failed operator fixture: {base}", file=sys.stderr)
        raise
    else:
        # All successful and failed generated raw logs, source-hidden tree,
        # package, snapshots and receipt remain under this private base for
        # independently checked archival custody. Never broadly delete.
        print(f"Retained generated successful operator fixture: {base}", flush=True)
