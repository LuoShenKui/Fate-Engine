"""Fixtures for importing rotation-only glTF motion from a matching rig.

No network or third-party asset is required. Both named clips move the
same joint but have different timing and poses.
"""
import argparse
import copy
import json
import math
import struct
from pathlib import Path


def make_document():
    payload = bytearray()
    document = {
        "asset": {"version": "2.0"},
        "scene": 0,
        "scenes": [{"nodes": [0]}],
        "nodes": [{"name": "Root", "children": [1, 2]}, {"name": "Arm"}, {"name": "Other"}],
        "buffers": [{"byteLength": 0}],
        "bufferViews": [],
        "accessors": [],
        "animations": [],
    }

    def floats(values, width):
        start = len(payload)
        payload.extend(struct.pack("<" + "f" * len(values), *values))
        i = len(document["accessors"])
        document["bufferViews"].append({
            "buffer": 0, "byteOffset": start, "byteLength": len(payload) - start,
        })
        a = {"bufferView": i, "componentType": 5126, "count": len(values) // width,
             "type": "SCALAR" if width == 1 else "VEC4"}
        if width == 1:
            a.update(min=[min(values)], max=[max(values)])
        document["accessors"].append(a)
        return i

    for name, duration, angle in (("Idle", 1.25, 0.21), ("Run", 0.75, 0.76)):
        seconds = floats((0, duration * .25, duration), 1)
        q = (0, 0, math.sin(angle / 2), math.cos(angle / 2))
        xyzw = floats((0, 0, 0, 1, *q, 0, 0, 0, 1), 4)
        document["animations"].append({
            "name": name,
            "samplers": [{"input": seconds, "output": xyzw, "interpolation": "LINEAR"}],
            "channels": [{"sampler": 0, "target": {"node": 1, "path": "rotation"}}],
        })
    document["buffers"][0]["byteLength"] = len(payload)
    return document, bytes(payload)


def write_glb(path, doc, binary):
    raw = json.dumps(doc, separators=(",", ":"), allow_nan=False).encode("utf-8")
    raw += b" " * (-len(raw) % 4)
    bin_padded = binary + b"\0" * (-len(binary) % 4)
    chunks = struct.pack("<I4s", len(raw), b"JSON") + raw
    chunks += struct.pack("<I4s", len(bin_padded), b"BIN\0") + bin_padded
    path.write_bytes(struct.pack("<4sII", b"glTF", 2, 12 + len(chunks)) + chunks)


def main():
    arg = argparse.ArgumentParser(description=__doc__)
    arg.add_argument("out", type=Path)
    out = arg.parse_args().out
    out.mkdir(parents=True, exist_ok=True)
    base, data = make_document()
    write_glb(out / "two-clips.glb", base, data)
    for name, mutate in (
        ("duplicate-track", lambda d: d["animations"][0]["channels"].append(
            copy.deepcopy(d["animations"][0]["channels"][0]))),
        ("ambiguous-bone", lambda d: d["nodes"][2].update(name="Arm")),
        ("wrong-parent", lambda d: (d["nodes"][0].update(children=[2]), d["nodes"][2].update(children=[1]))),
        ("different-rest", lambda d: d["nodes"][1].update(rotation=[0, 0, 1, 0])),
        ("step-interpolation", lambda d: d["animations"][0]["samplers"][0].update(interpolation="STEP")),
        ("unsupported-translation", lambda d: d["animations"][0]["channels"][0]["target"].update(path="translation")),
        ("out-of-bounds-keys", lambda d: d["accessors"][0].update(byteOffset=8192)),
    ):
        variant = copy.deepcopy(base)
        mutate(variant)
        write_glb(out / (name + ".glb"), variant, data)
    for name, offset, value in (
        ("repeated-time", 4, 0.0),
        ("overlong-duration", 8, 121.0),
        ("nonfinite-quaternion", 12, math.nan),
        ("nonunit-quaternion", 24, 2.0),
    ):
        variant = bytearray(data)
        struct.pack_into("<f", variant, offset, value)
        write_glb(out / (name + ".glb"), base, variant)


if __name__ == "__main__":
    main()
