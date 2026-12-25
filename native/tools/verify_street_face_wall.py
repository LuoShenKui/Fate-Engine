#!/usr/bin/env python3
"""Verify an opaque world-space wall suppresses eye replay on the authored street.

Only the test copies receive the synthetic GLB; the production scene is unchanged.
Visual-only geometry must not change the replay's physics or camera.
"""
import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
from verify_street_camera import measure, rows


def serialize(obj):
    return json.dumps(obj, indent=2).encode() + b"\n"


def wall_glb():
    xyz = [0., .3, -1.25, 0., 2.6, -1.25, 0., 2.6, 1.25, 0., .3, 1.25]
    sides = [0, 1, 2, 0, 2, 3, 2, 1, 0, 3, 2, 0]
    raw = struct.pack("<12f12H", *xyz, *sides)
    metafile = dict(asset={"version": "2.0"}, scene=0, scenes=[{"nodes": [0]}],
                    nodes=[{"mesh": 0}], buffers=[{"byteLength": len(raw)}],
                    meshes=[{"primitives": [{"attributes": {"POSITION": 0}, "indices": 1, "material": 0}]}],
                    materials=[{"pbrMetallicRoughness": {"baseColorFactor": [.65, .13, .08, 1.]}}],
                    bufferViews=[{"buffer": 0, "byteLength": 48}, {"buffer": 0, "byteOffset": 48, "byteLength": 24}],
                    accessors=[{"bufferView": 0, "count": 4, "type": "VEC3", "componentType": 5126,
                                "min": [0., .3, -1.25], "max": [0., 2.6, 1.25]},
                               {"bufferView": 1, "count": 12, "type": "SCALAR", "componentType": 5123}])
    header = json.dumps(metafile, separators=(",", ":")).encode()
    header += b" " * (-len(header) % 4)
    return struct.pack("<4sIII4s", b"glTF", 2, 28 + len(header) + len(raw), len(header), b"JSON") + header + \
        struct.pack("<I4s", len(raw), b"BIN\0") + raw


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runtime", type=Path)
    parser.add_argument("street", type=Path, help="Original authored street project directory")
    parser.add_argument("output", type=Path, help="New evidence directory")
    parser.add_argument("--donor-path",default=None,help="Existing signed static-mesh manifest, relative to street; defaults to historical prop manifest.")
    parser.add_argument("--wall-x", type=float, default=.72, help="Explicit foreground slab X for this authored route")
    parser.add_argument("--gates", type=int, nargs=3, default=(44,48,52), help="Three preselected positive control frames")
    parser.add_argument("--walk-reappears", type=int, default=60)
    parser.add_argument("--sprint-reappears", type=int, default=56)
    parser.add_argument("--workers", type=int, choices=(1,2), default=2, help="Bound concurrent native Vulkan processes")
    args = parser.parse_args()
    if not all(f in range(24,120,4) for f in (*args.gates,args.walk_reappears,args.sprint_reappears)) or len(set(args.gates))!=3:
        parser.error("All gate frames must be distinct valid face samples")
    if not -20 < args.wall_x < 20:
        parser.error("Wall position outside bounded authored street")
    exe, street, output = (p.resolve() for p in (args.runtime, args.street, args.output))
    output.mkdir()
    sha = lambda data: hashlib.sha256(data).hexdigest()
    tree = lambda root: {str(p.relative_to(root)): sha(p.read_bytes())
                         for p in sorted(root.rglob("*")) if p.is_file()}
    before = tree(street)
    runtime_before=sha(exe.read_bytes())
    facial = json.loads((street / "fate.project.json").read_bytes()).get("character", {}).get("facial_presentation")
    motion_expressions = bool(facial and facial.get("motion_expressions"))
    wall = wall_glb()
    digest = sha(wall)
    donor_path = (street / args.donor_path).resolve() if args.donor_path else next(iter(sorted(street.glob("prop-*/prop.asset.json"))))
    if not donor_path.is_relative_to(street): raise ValueError("Donor must be inside the source project")
    manifest = json.loads(donor_path.read_bytes())
    manifest["asset"].update(id="fate.scene.prop.test.street-wall", name="Synthetic wall test")
    manifest["runtime"].update(sha256=digest,entry="prop.glb")
    manifest["provenance"] = {"author": "Fate Engine", "source": "Generated test-only rectangle"}
    manifest["license"].update(id="CC0-1.0", attribution="not_required")
    projects = {}
    for name, position in {"clear": None, "wall": [args.wall_x, 0., 0.], "away": [args.wall_x, 0., 5.]}.items():
        project = output / name
        shutil.copytree(street, project)
        if position:
            folder = project / ("prop-" + digest)
            folder.mkdir()
            (folder / "prop.glb").write_bytes(wall)
            (folder / "prop.asset.json").write_bytes(serialize(manifest))
            recipe_path = project / "scene.recipe.json"
            recipe = json.loads(recipe_path.read_bytes())
            recipe["static_instances"].append(
                {"id": "npr-depth-test-wall", "asset_manifest": f"{folder.name}/prop.asset.json",
                 "runtime_sha256": digest, "collision_mode": "visual_only", "position_meters": position})
            recipe_path.write_bytes(serialize(recipe))
        projects[name] = project, tree(project)

    def run(job):
        action, name = job
        project, _ = projects[name]
        log = output / f"{action}-{name}.log"
        env = dict(os.environ, FATE_NATIVE_SMOKE_STREET_FACE_LAYERS="1", FATE_NATIVE_SMOKE_SOLE_TRACE="1",
                   FATE_NATIVE_SMOKE_STREET_CAMERA="orbit-near", FATE_NATIVE_SMOKE_SOLE_MATERIAL="F00_001_01_Shoes_01_CLOTH")
        env.pop("FATE_NATIVE_SMOKE_STREET_SPRINT", None)
        if action == "sprint":
            env["FATE_NATIVE_SMOKE_STREET_SPRINT"] = "sprint"
        with log.open("w") as out:
            subprocess.run([exe, "--smoke-project-headless", project / "fate.project.json"],
                           env=env, stdout=out, stderr=subprocess.STDOUT, check=True, timeout=240)
        content = log.read_text()
        camera, sole = rows(content, "StreetCamera", 8), rows(content, "Sole", 20)
        samples = [tuple(map(int, line.split(",")[1:])) for line in content.splitlines()
                   if line.startswith("StreetFaceLayers,")]
        if [r[0] for r in samples] != list(range(24, 120, 4)) or any(r[2] != 1 for r in samples):
            raise ValueError(f"{job}: missing exact off/on/off readback")
        expression = [line for line in content.splitlines() if line.startswith("StreetExpression,")]
        if facial and ([int(line.split(",")[1]) for line in expression] != list(range(168))):
            raise ValueError(f"{job}: missing facial exposure trace")
        if not facial and expression:
            raise ValueError(f"{job}: legacy project acquired facial exposure trace")
        motion = [line for line in content.splitlines() if line.startswith("StreetFaceMotion,")]
        if motion_expressions:
            clock = [line.split(",")[1:3] for line in expression]
            if [line.split(",")[1:3] for line in motion] != clock:
                raise ValueError(f"{job}: missing locomotion-expression publication trace")
            for previous, current in zip(expression, expression[1:]):
                values = current.split(",")
                if values[2] == "0" and values[3:] != previous.split(",")[3:]:
                    raise ValueError(f"{job}: expression changed during a held pose")
        elif motion:
            raise ValueError(f"{job}: legacy profile acquired motion-expression trace")
        return action, name, camera, sole, {r[0]: r[1] for r in samples}, expression, motion

    with ThreadPoolExecutor(args.workers) as executor:
        captures = {(a, n): (c, s, d, e, m) for a, n, c, s, d, e, m in executor.map(
            run, [(a, n) for a in ("walk", "sprint") for n in projects])}
    receipts = {}
    for action in ("walk", "sprint"):
        camera, sole, clear, expression, motion = captures[action, "clear"]
        sweep = measure(camera, sole, True, True)
        for name in ("wall", "away"):
            c, s, _, e, m = captures[action, name]
            if (c, s, e, m) != (camera, sole, expression, motion):
                raise ValueError(f"{action}: {name} changed 168-frame physical/camera/facial trace")
        blocked = captures[action, "wall"][2]
        away = captures[action, "away"][2]
        gates = {i: [clear[i], blocked[i], away[i]] for i in args.gates}
        for i, (a, b, c) in gates.items():
            # Native StreetCamera trace writes camera position before the look target.
            camera_x = camera[i][2]
            pivot_x = camera[i][5]
            if not (camera_x < args.wall_x < pivot_x and a > 0 and b == 0 and a == c):
                raise ValueError(f"{action}: frame {i} expected exposed/hidden/unchanged, got {a}/{b}/{c}")
        # The faster path exits the foreground slab earlier. Keep the transition
        # as an explicit positive control, rather than assuming a camera-to-root
        # segment is the camera-to-posed-eye segment at every frame.
        post = args.walk_reappears if action == "walk" else args.sprint_reappears
        if away != clear or clear[post] <= 0 or blocked[post] != clear[post]:
            raise ValueError(f"{action}: wall should preserve exposed views when outside the line of sight")
        receipts[action] = {**sweep, "physical_camera_frames_per_case": 168, "face_samples_per_case": 24,
                            "exposed_blocked_away_pixels": gates, "reappears_frame": post,
                            "reappears_pixels": blocked[post], "facial_records_per_case": len(expression)}
    if facial:
        walk, sprint = captures["walk", "clear"][3:], captures["sprint", "clear"][3:]
        # NPR42 permits different authored facial content when the accepted sprint
        # changes locomotion weights; the publication clock and wall invariance stay exact.
        # Legacy profiles still require the complete old expression trace to match.
        if motion_expressions:
            if [l.split(",")[1:3] for l in walk[0]] != [l.split(",")[1:3] for l in sprint[0]]:
                raise ValueError("Walk and sprint changed the facial exposure clock")
            if "sprinting" in facial["motion_expressions"]:
                active = [int(l.split(",")[1]) for l in sprint[1]
                          if l.split(",")[2] == "1" and float(l.split(",")[-1]) > 0.0]
                if not active or any(float(l.split(",")[-1]) != 0.0 for l in walk[1]):
                    raise ValueError("Missing positive authored sprint-expression control")
                # At positive sprint weight, configured motion expressions can differ.
                # This test retains exact within-action OFF/ON/OFF expression trace.
                authored = facial["motion_expressions"]
                if authored.get("sprinting") != authored.get("moving", facial.get("expression")):
                    if not any(walk[0][i].split(",")[3:] != sprint[0][i].split(",")[3:]
                               for i in active):
                        raise ValueError("Authored sprint expression never changed the actual result")
                receipts["sprint"]["sprint_expression_publications"] = active
            receipts["sprint"]["shared_facial_publication_clock"] = True
        elif walk[0] != sprint[0]:
            raise ValueError("Walk and sprint changed the facial exposure clock")
    if sha(exe.read_bytes())!=runtime_before:
        raise ValueError("Native executable changed during replay")
    if before != tree(street) or any(files != tree(project) for project, files in projects.values()):
        raise ValueError("Replay mutated a project file")
    (output / "receipt.json").write_bytes(serialize({"runtime_sha256": runtime_before,
        "fixture_wall_sha256": digest, "wall_x": args.wall_x, "gate_frames": args.gates, "untouched_original_project_files": len(before), "cases": receipts}))
    print((output / "receipt.json").read_text(), end="")


if __name__ == "__main__":
    main()
