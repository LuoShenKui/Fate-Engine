#!/usr/bin/env python3
"""Actual generic feature UI witness, same pinned original Blender technical rig."""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from native_generic_feature_composition_fixture import project, rotation, GROUPS
from native_project_v2_control_bake_fixture import verify_source
from native_project_v2_dcc_precision_fixture import EPS, flat, diff
from native_project_v2_precision_fixture import sha, inventory


def main(repo, exe):
    asset, rig, mapping, sources = verify_source(repo)
    assert GROUPS == ("grasp-a", "tail", "wing-a")
    base = Path(tempfile.mkdtemp(prefix="fate-feature-preview-ui-")).resolve()
    print("Retained private actual generic feature UI evidence:", base, flush=True)
    inputs = base / "inputs"
    inputs.mkdir(mode=0o700)
    rows = [project(repo, inputs / g, asset, sources[g][0]) for g in GROUPS]
    foreign = project(repo, inputs / "foreign", asset, sources["wing-a"][0], "foreign")
    active, pin = rows[2]
    relocated = inputs / "relocated"
    shutil.copytree(active.parent, relocated)
    ordinary = inputs / "ordinary"
    for name in ("native/fixtures/navigation.project.json", "native/fixtures/navigation.recipe.json",
                 "native/fixtures/navigation.brick.lock.json", "native/fixtures/navigation.asset.json",
                 "native/fixtures/navigation_ring.glb", "systems/brick/packages/door/manifest.json",
                 "style/profiles/anime/programmable-cel-v1.json"):
        out = ordinary / name
        out.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(repo / name, out)
    before = inventory(inputs)
    env = {k: v for k, v in os.environ.items() if not k.startswith("FATE_NATIVE_")}
    env.pop("DISPLAY", None)
    env.pop("WAYLAND_DISPLAY", None)
    env.update(FATE_NATIVE_RENDERER="vulkan", LP_NUM_THREADS="1", XDG_RUNTIME_DIR=str(base))
    args = [str(exe), str(ordinary / "native/fixtures/navigation.project.json"), str(active), pin,
            str(relocated / "project.json"), str(foreign[0]), foreign[1], "--feature-preview",
            str(rows[0][0]), rows[0][1], str(rows[1][0]), rows[1][1]]
    stdout = stderr = b""
    status = {}
    try:
        result = subprocess.run(args, env=env, cwd=base, capture_output=True, timeout=180)
        stdout, stderr = result.stdout, result.stderr
        status = {"returncode": result.returncode}
    except subprocess.TimeoutExpired as exc:
        stdout, stderr = exc.stdout or b"", exc.stderr or b""
        status = {"timeout": 180}
    finally:
        for name, data in (("ui.stdout", stdout), ("ui.stderr", stderr),
                           ("ui-result.json", json.dumps(status, sort_keys=True).encode())):
            with (base / name).open("xb") as f:
                f.write(data)
        assert inventory(inputs) == before
        verify_source(repo)
    assert status == {"returncode": 0}, (status, stdout, stderr)
    text = stdout.decode()
    assert "ACTUAL_GENERIC_FEATURE_PREVIEW_UI" in text
    frames = [json.loads(x.split(",", 1)[1]) for x in text.splitlines() if x.startswith("GenericFeatureFrame,")]
    assert [x["label"] for x in frames] == ["two-zero", "two", "mixed", "reset-grasp-a", "reset-tail", "reset-wing-a", "zero"]
    expected = [{"grasp-a": 0., "tail": 0.}, {"grasp-a": .25, "tail": .5}, dict(zip(GROUPS, (.25,.5,.75), strict=True))]
    expected += [{g: 0. if g == reset else expected[2][g] for g in GROUPS} for reset in GROUPS]
    expected += [dict.fromkeys(GROUPS, 0.)]
    peak_matrix = peak_skin = 0.
    nodes = {g: rig.related(sources[g][4])[0] for g in GROUPS}
    vertices = {g: rig.related(sources[g][4])[1] for g in GROUPS}
    for frame, clocks in zip(frames, expected, strict=True):
        assert frame["clocks"] == clocks and len(frame["pose"]) == 20 and len(frame["skin"]) == 54
        merged = {"tracks": []}
        for group, time in clocks.items():
            clip = sources[group][1]
            for track in clip["tracks"]:
                merged["tracks"].append({"node": track["node"], "rotation_xyzw": [[0., *rotation(track["rotation_xyzw"], time % clip["duration_seconds"])]]})
        fk = rig.world(merged, 0.)
        skin = rig.skin(fk)
        for i, p in enumerate(frame["pose"]):
            d = diff(p, flat(fk[i]));peak_matrix = max(peak_matrix, d);assert d <= EPS
        for i, p in enumerate(frame["skin"]):
            d = diff(p, skin[i]);peak_skin = max(peak_skin, d);assert d <= EPS
        zero = frames[0] if len(clocks) == 2 else frames[-1]
        protected = set(range(20)) - set().union(*(nodes[g] for g in clocks))
        unaffected = set(range(54)) - set().union(*(vertices[g] for g in clocks))
        for i in protected:assert frame["pose"][i] == zero["pose"][i]
        for i in unaffected:assert frame["skin"][i] == zero["skin"][i]
    for frame, group in zip(frames[3:6], GROUPS, strict=True):
        for i in set(range(20)) - nodes[group]:assert frame["pose"][i] == frames[2]["pose"][i]
        for i in set(range(54)) - vertices[group]:assert frame["skin"][i] == frames[2]["skin"][i]
        assert any(frame["pose"][i] != frames[2]["pose"][i] for i in nodes[group])
        assert any(frame["skin"][i] != frames[2]["skin"][i] for i in vertices[group])
    pixel_rows = [line.split(",")[1:] for line in text.splitlines() if line.startswith("GenericFeaturePixels,")]
    assert len(pixel_rows) == 1 and len(pixel_rows[0]) == 3
    pixels = list(map(int, pixel_rows[0]));assert sum(n >= 16 for n in pixels) >= 2
    proof = {"groups":GROUPS,"actual_fixed_rgba_pixel_deltas":pixels,"independent_world_max_error":peak_matrix,
             "independent_skin_max_error":peak_skin,"actual_frames":len(frames),"exact_reset_protection":True,
             "exact_source_inventory":True,"actual_refusals_retained":True,"production_admitted":False,
             "raw_stdout_sha256":sha(base/"ui.stdout"),"raw_stderr_sha256":sha(base/"ui.stderr")}
    with (base/"receipt.json").open("x") as f:json.dump(proof,f,indent=2)
    print(json.dumps(proof, sort_keys=True))


if __name__ == "__main__":
    assert len(sys.argv) == 3
    main(Path(sys.argv[1]).resolve(strict=True),Path(sys.argv[2]).resolve(strict=True))
