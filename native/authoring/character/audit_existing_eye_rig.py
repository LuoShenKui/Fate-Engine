#!/usr/bin/env python3
"""Read-only inventory of exact original Fate and reference GLB/VRM eye rigs.

No model import, geometry change, gaze synthesis, or production admission.
Run with explicit authorized local files; deterministic JSON goes to stdout.
"""
import argparse
from collections import Counter
import hashlib
import json
import math
from pathlib import Path
import struct
import sys

LIMIT = 64 * 1024 * 1024
SURFACES = ("Fate_Eye_Surface_L", "Fate_Eye_Surface_R")
LIDS = tuple(f"Fate_EyelidSkin_{part}_{side}"
             for part in ("Upper", "Lower") for side in ("L", "R"))


def require(ok, reason):
    if not ok:
        raise ValueError(reason)


def read_glb(path):
    require(path.is_file() and not path.is_symlink() and 20 <= path.stat().st_size <= LIMIT,
            "expected bounded ordinary explicit GLB")
    raw = path.read_bytes()
    require(len(raw) <= LIMIT, "GLB exceeds budget")
    magic, version, declared = struct.unpack_from("<4sII", raw)
    require((magic, version, declared) == (b"glTF", 2, len(raw)), "GLB header")
    cursor, chunks = 12, {}
    while cursor < len(raw):
        require(cursor + 8 <= len(raw), "truncated chunk header")
        size, kind = struct.unpack_from("<I4s", raw, cursor)
        cursor += 8
        require(size % 4 == 0 and size <= len(raw) - cursor and kind not in chunks,
                "invalid/duplicate GLB chunk")
        chunks[kind] = raw[cursor:cursor + size]
        cursor += size
    require(cursor == len(raw) and b"JSON" in chunks and b"BIN\0" in chunks, "GLB chunks")
    doc = json.loads(chunks[b"JSON"])
    data = chunks[b"BIN\0"]
    require(len(doc["buffers"]) == 1 and "uri" not in doc["buffers"][0] and
            0 <= len(data) - doc["buffers"][0]["byteLength"] <= 3, "embedded buffer only")
    return hashlib.sha256(raw).hexdigest(), doc, data


def accessor(doc, data, index, expected_type):
    a = doc["accessors"][index]
    require(a.get("type") == expected_type and "sparse" not in a and "bufferView" in a,
            "only dense expected accessor")
    v = doc["bufferViews"][a["bufferView"]]
    require(v["buffer"] == 0, "embedded accessor buffer")
    code = {5121: "B", 5123: "H", 5126: "f"}.get(a["componentType"])
    require(code is not None, "unexpected accessor component")
    width = {"VEC3": 3, "VEC4": 4}[expected_type]
    fmt = "<" + code * width
    size = struct.calcsize(fmt)
    local = a.get("byteOffset", 0)
    start = v.get("byteOffset", 0)
    stride = v.get("byteStride", size)
    count = a["count"]
    require(0 < count <= 65536 and stride >= size and local >= 0 and
            local + (count - 1) * stride + size <= v["byteLength"] and
            0 <= start <= start + v["byteLength"] <= len(data), "accessor bounds")
    rows = [struct.unpack_from(fmt, data, start + local + i * stride) for i in range(count)]
    if a.get("normalized", False):
        require(code in ("B", "H"), "normalized integer accessor")
        divisor = 255 if code == "B" else 65535
        rows = [tuple(x / divisor for x in row) for row in rows]
    return rows


def measure(path, original):
    sha, doc, data = read_glb(path)
    names = [node.get("name", "") for node in doc["nodes"]]
    joints = sorted({i for skin in doc["skins"] for i in skin["joints"]})
    require(all(0 <= i < len(names) for i in joints), "palette node bounds")

    def eye_name(name):
        return "eye" in name.lower() or "iris" in name.lower()

    result = dict(asset_sha256=sha, joint_union_count=len(joints),
                  skin_palette_lengths=[len(s["joints"]) for s in doc["skins"]],
                  eye_named_joint_nodes=[names[i] for i in joints if eye_name(names[i])],
                  eye_named_nonjoint_nodes=[name for i, name in enumerate(names)
                                            if i not in joints and eye_name(name)])
    if not original:
        # Reference compatibility inventory only; never used to approve Fate rig.
        return result

    result["joint_names"] = [names[i] for i in joints]
    result["assumed_benchmark_eye_joint_names_present"] = {
        name: name in result["joint_names"] for name in ("Fate_Eye_L", "Fate_Eye_R")}
    report = {}
    for name in SURFACES + LIDS:
        ids = [i for i, n in enumerate(names) if n == name]
        if not ids:
            require(name not in SURFACES, "required original eye surface absent")
            continue
        require(len(ids) == 1 and ids[0] not in joints, "eye role must be a unique mesh node")
        node = doc["nodes"][ids[0]]
        mesh = doc["meshes"][node["mesh"]]
        palette = doc["skins"][node["skin"]]["joints"]
        require(len(mesh["primitives"]) == 1, "single original eye role primitive")
        p = mesh["primitives"][0]
        attrs = p["attributes"]
        require("JOINTS_1" not in attrs and "WEIGHTS_1" not in attrs,
                "unexpected extra skin influences")
        pos = accessor(doc, data, attrs["POSITION"], "VEC3")
        ji = accessor(doc, data, attrs["JOINTS_0"], "VEC4")
        ws = accessor(doc, data, attrs["WEIGHTS_0"], "VEC4")
        require(len(pos) == len(ji) == len(ws), "eye role accessor count")
        hist = Counter()
        max_sum_error = 0.
        for joint_row, weight_row in zip(ji, ws):
            require(all(math.isfinite(w) and 0 <= w <= 1 for w in weight_row),
                    "finite nonnegative normalized weights")
            max_sum_error = max(max_sum_error, abs(sum(weight_row) - 1.))
            for j, w in zip(joint_row, weight_row):
                require(isinstance(j, int) and 0 <= j < len(palette), "joint range")
                if w > 0:
                    hist[names[palette[j]]] += 1
        targets = p.get("targets", [])
        target_names = mesh.get("extras", {}).get("targetNames", [])
        require(not target_names or len(target_names) == len(targets), "target name count")
        report[name] = dict(vertices=len(pos), nonzero_weight_influence_counts=dict(sorted(hist.items())),
                            maximum_weight_sum_error=max_sum_error, morph_target_count=len(targets),
                            morph_target_names=target_names)
        # This is a baseline-specific diagnostic, not a universal gaze gate.
        require(hist == {"Fate_Head": len(pos)} and max_sum_error == 0.,
                "existing original eye/lid owner no longer exclusively rigid Head")
    result["eye_and_lid_roles"] = report
    require(len(joints) == 38 and not result["eye_named_joint_nodes"] and
            not any(result["assumed_benchmark_eye_joint_names_present"].values()),
            "existing original baseline joint inventory changed; review new revision separately")
    return result


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for role in ("template", "studio", "cooked", "reference"):
        p.add_argument("--" + role, type=Path, required=True)
    args = p.parse_args()
    result = dict(version=1, kind="existing_original_eye_rig_inventory_not_gaze_admission",
                  original={role: measure(getattr(args, role), True)
                            for role in ("template", "studio", "cooked")},
                  compatibility_reference=measure(args.reference, False),
                  original_named_eye_joint_gaze_available=False,
                  source_mutated=False, native_or_visual_gaze_accepted=False)
    print(json.dumps(result, indent=2, sort_keys=True, allow_nan=False))


if __name__ == "__main__":
    try:
        main()
    except (KeyError, IndexError, ValueError, OSError, struct.error) as e:
        sys.exit(f"Eye rig inventory refused: {e}")
