"""Review-only conversion of Fate's original V03 run. Run in Blender background.
No Project writes, no signature, no legacy guard widening.
"""
import argparse
import copy
import hashlib
import json
import math
from pathlib import Path
import struct
import sys
import bpy
from mathutils import Matrix, Quaternion, Vector

def need(condition, message):
    if not condition:
        raise ValueError(message)

def sha(raw):
    return hashlib.sha256(raw).hexdigest()

def read(path):
    raw = Path(path).read_bytes()
    need(0 < len(raw) <= 64 * 1024 * 1024, "bounded review input")
    return raw

def document(path):
    raw = read(path)
    return json.loads(raw), sha(raw)

def canonical(obj):
    return json.dumps(obj, sort_keys=True, separators=(",", ":"), allow_nan=False).encode()

def glb(raw):
    need(len(raw) >= 20, "truncated GLB")
    magic, version, total, size, tag = struct.unpack_from("<5I", raw)
    need(magic == 0x46546c67 and version == 2 and total == len(raw) and
         tag == 0x4e4f534a and 20 + size <= len(raw), "invalid GLB")
    return json.loads(raw[20:20 + size])

def digest(value):
    return isinstance(value, str) and len(value) == 64 and all(c in "0123456789abcdef" for c in value)

def local(path, ref):
    p = Path(ref)
    need(not p.is_absolute() and p.parts and all(x not in ("..", ".") for x in p.parts), "project-local path")
    q = path / p
    need(q.resolve() == q and q.is_file(), "ordinary project-local file")
    return q

def unit(row):
    need(isinstance(row, list) and len(row) == 4 and all(type(x) in (int, float) and math.isfinite(x) for x in row)
         and abs(sum(x * x for x in row) - 1) <= .0002, "finite unit quaternion")
    return Quaternion((row[3], *row[:3])).normalized()

def xyzw(q):
    return [q.x, q.y, q.z, q.w]

def matrix_error(a, b):
    return max(abs(a[i][j] - b[i][j]) for i in range(4) for j in range(4))

def native_matrix(node):
    need("matrix" not in node, "reviewed named rig expects glTF TRS")
    return (Matrix.Translation(node.get("translation", [0, 0, 0])) @
            unit(node.get("rotation", [0, 0, 0, 1])).to_matrix().to_4x4() @
            Matrix.Diagonal((*node.get("scale", [1, 1, 1]), 1)))

def rig_proof(recipe, rig, native):
    nodes = native["nodes"]
    parents = {}
    by = {}
    for i, node in enumerate(nodes):
        by.setdefault(node.get("name"), []).append(i)
        for child in node.get("children", []):
            need(type(child) is int and 0 <= child < len(nodes) and child not in parents, "native hierarchy")
            parents[child] = i
    def idx(n):
        need(len(by.get(n, [])) == 1, "ambiguous native bone " + n)
        return by[n][0]
    def world(i, stack=()):
        need(i not in stack, "native hierarchy cycle")
        loc = native_matrix(nodes[i])
        return world(parents[i], (*stack, i)) @ loc if i in parents else loc
    data = [[b.name, b.parent.name if b.parent else None,
             [[float(b.matrix_local[i][j]) for j in range(4)] for i in range(4)]]
            for b in sorted(rig.data.bones, key=lambda b: b.name)]
    rest_sha = sha(json.dumps(data, separators=(",", ":")).encode())
    need(rest_sha == recipe["rig_rest_signature"], "DCC rest signature differs")
    print("Actual DCC armature", rig.name, matrix_error(rig.matrix_world, Matrix.Identity(4)))
    need(rig.type == "ARMATURE" and matrix_error(rig.matrix_world, Matrix.Identity(4)) <= 1e-5,
         "DCC armature must retain reviewed world frame")
    g = Matrix(((1, 0, 0, 0), (0, 0, 1, 0), (0, -1, 0, 0), (0, 0, 0, 1)))
    native_armature = idx("Fate_HeadRig_v01")
    need(matrix_error(world(native_armature), Matrix.Identity(4)) <= 1e-5, "native armature world frame differs")
    tracks = recipe["new_authored_rotation_keys_xyzw_local"]
    need(set(tracks) == {b.name for b in rig.data.bones} and len(tracks) == 38, "exact named DCC rig tracks")
    proven = {}
    max_child, max_world = 0., 0.
    for b in rig.data.bones:
        i = idx(b.name)
        parent = idx(b.parent.name) if b.parent else native_armature
        need(parents.get(i) == parent, "native parent differs " + b.name)
        actual = native_matrix(nodes[i])
        expected = b.parent.matrix_local.inverted() @ b.matrix_local if b.parent else g @ b.matrix_local
        err = matrix_error(actual, expected)
        global_err = matrix_error(world(i), g @ b.matrix_local)
        need(err <= .0001 and global_err <= .0002, "DCC/native rest discrepancy " + b.name)
        if b.parent:
            max_child = max(max_child, err)
        else:
            need(b.name == "Fate_Root" and matrix_error(actual, Matrix.Identity(4)) <= 1e-5,
                 "root translation frame is not exact native +X/+Y/+Z")
        max_world = max(max_world, global_err)
        proven[b.name] = unit(nodes[i].get("rotation", [0, 0, 0, 1]))
    need(matrix_error(g @ rig.data.bones["Fate_Root"].matrix_local, Matrix.Identity(4)) <= 1e-5, "root basis changed")
    return proven, {"dcc_rest_sha256": rest_sha, "nodes_verified": len(proven),
                    "child_local_max_error": max_child, "native_world_max_error": max_world,
                    "dcc_root_to_native_model_error": matrix_error(g @ rig.data.bones["Fate_Root"].matrix_local, Matrix.Identity(4)),
                    "native_model_axes": {"x": "DCC +X lateral", "y": "DCC +Z height", "z": "DCC -Y external travel"}}

def convert(recipe, baseline, rests):
    need(recipe["kind"] == "offline_new_original_run_motion_baseline_not_native_guard_compatible" and
         recipe["native_admitted"] is False and recipe["visual_accepted"] is False, "source scope not review-only")
    clock = recipe["native_old_key_clock_seconds"]
    need(len(clock) == 17 and clock[0] == 0 and clock[-1] == recipe["duration_seconds"] and
         all(type(x) in (int, float) and math.isfinite(x) for x in clock) and
         all(a < b for a, b in zip(clock, clock[1:])) and
         all(abs(x - i / 24) < 1e-6 for i, x in enumerate(clock)), "original 17-key clock")
    need(baseline["duration_seconds"] == recipe["duration_seconds"] and baseline["version"] == 1 and
         all([k[0] for k in t["rotation_xyzw"]] == clock for t in baseline["tracks"]), "old signed clock differs")
    need(recipe["logical_speed_mps"] == 1.875 and abs(recipe["logical_travel_m"] - 1.25) < 1e-6 and
         recipe["logical_horizontal_root_y_external"] is True and recipe["support_fraction_per_leg"] == .4,
         "original travel/cadence contract differs")
    raw = recipe["new_authored_rotation_keys_xyzw_local"]
    need(set(raw) == set(rests), "rest proof track mismatch")
    tracks = []
    for name in sorted(raw):
        rows = raw[name]
        need(len(rows) == len(clock) and rows[0] == rows[-1], "nonperiodic correction " + name)
        # DCC pose correction is relative to the proven native rest quaternion.
        out = [[time, *xyzw((rests[name] @ unit(q)).normalized())] for time, q in zip(clock, rows)]
        tracks.append({"node": name, "rotation_xyzw": out})
    need(all(row == [0., 0., 0., 1.] for row in raw["Fate_Root"]), "unexpected root rotation")
    root = recipe["new_visual_root_translation_keys_xyz_local"]
    need(len(root) == len(clock) and root[0] == root[-1], "nonperiodic root")
    for p in root:
        need(isinstance(p, list) and len(p) == 3 and all(type(x) in (int, float) and math.isfinite(x) for x in p)
             and abs(p[0]) <= .020001 and -.058001 <= p[1] <= -.004999 and p[2] == 0, "unreviewed root displacement")
    x = [[i / 16, p[0]] for i, p in enumerate(root)]
    y = [[i / 16, p[1]] for i, p in enumerate(root)]
    need(max(p[1] for p in x) > .0199 and min(p[1] for p in x) < -.0199, "authored lateral channel missing")
    clip = {"version": 1, "duration_seconds": recipe["duration_seconds"], "tracks": tracks}
    return clip, x, y

def main():
    args = sys.argv[sys.argv.index("--") + 1:]
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--source", type=Path, required=True)
    ap.add_argument("--contact-receipt", type=Path, required=True)
    ap.add_argument("--source-replay-receipt", type=Path, required=True)
    ap.add_argument("--project", type=Path, required=True)
    ap.add_argument("--output", type=Path, required=True)
    a = ap.parse_args(args)
    source, source_sha = document(a.source)
    contacts, contacts_sha = document(a.contact_receipt)
    replay, replay_sha = document(a.source_replay_receipt)
    project, project_sha = document(a.project)
    need(source_sha == "535913a2d79293f495b63f6fe730b3631fe0c4834591ba2a2de2734d1510b89b" and
         source_sha == replay["first_recipe_sha256"] == replay["replay_recipe_sha256"] and
         replay["recipe_byte_exact"] is True and replay["body_skin_and_skinned_garment_gate_both_runs"] is True and
         replay["native_admitted"] is False and replay["physical_or_visual_accepted"] is False, "source replay receipt differs")
    need(contacts["source_private_body_sha256"] == sha(read(bpy.data.filepath)) and
         replay["body_v03_source_a_private_sha256"] == contacts["source_private_body_sha256"] and
         contacts["rig_rest_signature"] == source["rig_rest_signature"] and contacts["skin_pass"] is True and
         contacts["skinned_garment_contact_pass"] is True and contacts["native_admitted"] is False and
         contacts["visual_accepted"] is False and contacts["sample_48hz_count"] == 33 and
         contacts["actual_both_feet_clear_gt_8mm_samples"] == contacts["intended_flight_samples"] == [13,14,15,29,30,31],
         "exact original offline contact receipt differs")
    root = a.project.resolve().parent
    char = project["character"]
    modes = char["locomotion"]
    baseline, baseline_sha = document(local(root, modes["move"]["path"]))
    need(baseline_sha == modes["move"]["sha256"] == source["old_move_sha256"] ==
         contacts["old_move_sha256"] == replay["original_move_sha256"], "signed old Move digest differs")
    need(char["presentation_pose_hz"] == 12 and char["binding"] == "player" and modes["player_speed_mps"] ==
         modes["move_speed_mps"] == source["logical_speed_mps"] and modes["walk_cycle_meters"] == 1.25,
         "signed player presentation/cadence differs")
    manifest_path = local(root, char["asset_manifest"])
    manifest, manifest_sha = document(manifest_path)
    model = read(local(manifest_path.parent, manifest["runtime"]["entry"]))
    model_sha = sha(model)
    need(model_sha == manifest["runtime"]["sha256"] ==
         "dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9", "review exact signed V03 cooked runtime only")
    scenes = [s for s in bpy.data.scenes if s.get("fate_offline_body_v03")]
    need(len(scenes) == 1, "actual V03 authored scene required")
    scene = scenes[0]
    bpy.context.window.scene = scene
    bpy.context.view_layer.update()
    rig = scene.objects[scene["fate_keypose_rig"]]
    body = scene.objects["Fate_OriginalBody_Authoring_v03_UNAPPROVED"]
    body_sha = sha(canonical([list(v.co) for v in body.data.vertices]))
    need(body_sha == source["source_body_v03_stream_sha_reference"], "actual V03 body positions changed")
    native = glb(model)
    rests, rig_receipt = rig_proof(source, rig, native)
    clip, x, y = convert(source, baseline, rests)
    negative_cases = []
    def rejects(label, operation):
        try:
            operation()
        except ValueError:
            negative_cases.append(label)
        else:
            raise ValueError("review negative unexpectedly admitted: " + label)
    bad = copy.deepcopy(source);bad["new_authored_rotation_keys_xyzw_local"].pop("Fate_Hand.L")
    rejects("missing_authored_track", lambda:convert(bad, baseline, rests))
    bad = copy.deepcopy(source);bad["new_visual_root_translation_keys_xyz_local"][1][2] = .02
    rejects("unexpected_forward_root", lambda:convert(bad, baseline, rests))
    bad = copy.deepcopy(source)
    for p in bad["new_visual_root_translation_keys_xyz_local"]:p[0] = 0
    rejects("silently_dropped_lateral_root", lambda:convert(bad, baseline, rests))
    bad = copy.deepcopy(source);bad["native_old_key_clock_seconds"][1] += .001
    rejects("modified_old_clock", lambda:convert(bad, baseline, rests))
    bad = copy.deepcopy(native)
    next(n for n in bad["nodes"] if n.get("name") == "Fate_Root")["translation"] = [.01,0,0]
    rejects("changed_native_root_frame", lambda:rig_proof(source, rig, bad))
    bad = copy.deepcopy(native)
    next(n for n in bad["nodes"] if n.get("name") == "Fate_Hand.L")["translation"] = [0,0,0]
    rejects("changed_native_child_rest", lambda:rig_proof(source, rig, bad))
    bad = copy.deepcopy(source);bad["new_authored_rotation_keys_xyzw_local"]["Fate_Pelvis"][1] = [2,0,0,0]
    rejects("nonunit_pose_correction", lambda:convert(bad, baseline, rests))
    # Native review only; do not publish or modify a Project. Both root channels
    # remain explicit and are not silently projected into a vertical-only gait.
    review = {"schema": "fate.original-full-run-review.v1", "status": "unsigned_review_only",
              "source_sha256": source_sha, "source_replay_sha256": replay_sha, "offline_contact_sha256": contacts_sha,
              "old_project_sha256": project_sha, "old_move_sha256": baseline_sha,
              "asset_manifest_sha256": manifest_sha, "runtime_sha256": model_sha,
              "source_body_positions_sha256": body_sha, "rig": rig_receipt,
              "native_rotation_draft": clip, "rotation_draft_canonical_sha256": sha(canonical(clip)),
              "move_visual_root_y_curve": y, "move_visual_root_x_curve_review_only": x,
              "preserved_original_root_translation_local": source["new_visual_root_translation_keys_xyz_local"],
              "support_windows_review_only": [[0,.4,.015],[.5,.9,.015]],
              "unchanged_caps": {"max_correction_m":.08,"max_planted_slip_mps":.12,"max_support_edge_slip_mps":.6},
              "admission_blockers": ["new protected gait baseline requires independent native rolling-support and runtime closure",
                  "lateral root requires explicit reviewed runtime channel", "no signed project or art acceptance"],
              "negative_cases_rejected": negative_cases,
              "native_admitted": False, "physical_or_visual_accepted": False}
    need(not a.output.exists() and not a.output.resolve().is_relative_to(root), "new external review file only")
    a.output.write_bytes(canonical(review) + b"\n")
    print("Exact review only:", sha(a.output.read_bytes()), rig_receipt)

if __name__ == "__main__":
    main()
