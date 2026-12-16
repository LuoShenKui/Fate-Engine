#!/usr/bin/env python3
"""Generate the tiny original glTF skin regression fixture (no external assets)."""
import json
import struct
from pathlib import Path

IDENTITY = (1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1)
SECOND = (*IDENTITY[:12], -1, 0, 0, 1)
parts = [
    struct.pack("<9f", 0, 0, 0, 1, 0, 0, 0, 1, 0),
    struct.pack("<12B", 0,1,0,0, 1,0,0,0, 0,1,0,0),
    struct.pack("<12f", 1,0,0,0, 1,0,0,0, 0.25,0.75,0,0),
    struct.pack("<32f", *IDENTITY, *SECOND),
    struct.pack("<3H", 0,1,2),
]
binary = b"".join(parts)
data = {
    "asset": {"version": "2.0", "generator": "Fate native skin test fixture"},
    "buffers": [{"byteLength": len(binary)}],
    "bufferViews": [{"buffer": 0, "byteOffset": sum(map(len, parts[:i])), "byteLength": len(part)}
                    for i, part in enumerate(parts)],
    "accessors": [
        {"bufferView": 0, "componentType": 5126, "count": 3, "type": "VEC3", "min": [0,0,0], "max": [1,1,0]},
        {"bufferView": 1, "componentType": 5121, "count": 3, "type": "VEC4"},
        {"bufferView": 2, "componentType": 5126, "count": 3, "type": "VEC4"},
        {"bufferView": 3, "componentType": 5126, "count": 2, "type": "MAT4"},
        {"bufferView": 4, "componentType": 5123, "count": 3, "type": "SCALAR"},
    ],
    "nodes": [{"mesh": 0, "skin": 0}, {"name": "Root", "children": [2]}, {"name": "Child", "translation": [1, 0, 0]}],
    "skins": [{"joints": [1,2], "skeleton": 1, "inverseBindMatrices": 3}],
    "meshes": [{"primitives": [
        {"attributes": {"POSITION": 0, "JOINTS_0": 1, "WEIGHTS_0": 2}, "indices": 4},
        {"attributes": {"POSITION": 0, "JOINTS_0": 1, "WEIGHTS_0": 2}, "indices": 4}
    ]}],
    "scenes": [{"nodes": [0,1]}], "scene": 0,
}
encoded = json.dumps(data, separators=(",", ":")).encode()
encoded += b" " * (-len(encoded) % 4)
binary += b"\0" * (-len(binary) % 4)
blob = struct.pack("<4sII", b"glTF", 2, 28 + len(encoded) + len(binary))
blob += struct.pack("<I4s", len(encoded), b"JSON") + encoded
blob += struct.pack("<I4s", len(binary), b"BIN\0") + binary
Path(__file__).resolve().parent.parent.joinpath("fixtures/skinned_triangle.glb").write_bytes(blob)
