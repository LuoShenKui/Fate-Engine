#!/usr/bin/env python3
"""Construct original dense/sparse morph streams on the repository skin fixture."""
import copy
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def make_fixture(source):
    blob = Path(source).read_bytes()
    json_size = struct.unpack_from("<I", blob, 12)[0]
    asset = json.loads(blob[20:20 + json_size])
    binary_size = struct.unpack_from("<I", blob, 20 + json_size)[0]
    base = blob[28 + json_size:28 + json_size + binary_size]
    binary = bytearray(base[:asset["buffers"][0]["byteLength"]])

    def view(payload, **attrs):
        binary.extend(bytes(-len(binary) % 4))
        i = len(asset["bufferViews"])
        asset["bufferViews"].append(dict(buffer=0, byteOffset=len(binary), byteLength=len(payload), **attrs))
        binary.extend(payload)
        return i

    def accessor(**attrs):
        i = len(asset["accessors"])
        asset["accessors"].append(dict(componentType=5126, type="VEC3", count=3, **attrs))
        return i

    dense = accessor(bufferView=view(struct.pack("<12f", .125, 0, 0, 42, .25, 0, 0, 43, .5, 0, 0, 44),
                                     byteStride=16), min=[.125, 0, 0], max=[.875, .75, 0])
    indices = view(b"\0\2")
    values = view(struct.pack("<6f", .875, 0, 0, 0, .75, 0))
    sparse_base = copy.deepcopy(asset["accessors"][dense])
    # Give the second primitive the same POSITION accessor but a different morph.
    alternate = accessor(bufferView=view(struct.pack("<9f", 0, 0, 0, 0, 0, .5, 0, 0, 0)),
                         min=[0, 0, 0], max=[0, 0, .5])
    normals = accessor(bufferView=view(struct.pack("<9f", 0, 0, 1, 0, 0, 1, 0, 0, 1)))
    normal_delta = accessor(sparse={"count": 2, "indices": {"bufferView": indices, "componentType": 5121},
                                    "values": {"bufferView": values}})
    asset["accessors"][dense]["sparse"] = copy.deepcopy(asset["accessors"][normal_delta]["sparse"])
    mesh = asset["meshes"][0]
    mesh["weights"] = [0.75]
    mesh["extras"] = {"targetNames": ["Cheek 45"]}
    for j, primitive in enumerate(mesh["primitives"]):
        primitive["attributes"]["NORMAL"] = normals
        primitive["targets"] = [{"POSITION": [dense, alternate][j], "NORMAL": normal_delta}]
    asset["nodes"][0]["weights"] = [0.25]
    asset["nodes"].append({"mesh": 0, "skin": 0})
    asset["scenes"][0]["nodes"].append(3)
    asset["buffers"][0]["byteLength"] = len(binary)
    binary.extend(bytes(-len(binary) % 4))

    return asset, binary, dense, sparse_base, indices, values


def wire(document, payload):
    encoded = json.dumps(document, separators=(",", ":")).encode()
    encoded += b" " * (-len(encoded) % 4)
    return (struct.pack("<4sII", b"glTF", 2, 28 + len(encoded) + len(payload))
            + struct.pack("<I4s", len(encoded), b"JSON") + encoded
            + struct.pack("<I4s", len(payload), b"BIN\0") + payload)

def main(exe, source):
    asset, binary, dense, sparse_base, indices, values = make_fixture(source)
    with tempfile.TemporaryDirectory() as folder:
        for case in ("valid", "nonfinite", "duplicate", "wrong-type"):
            document, payload = copy.deepcopy(asset), bytearray(binary)
            if case == "nonfinite":
                struct.pack_into("<f", payload, asset["bufferViews"][values]["byteOffset"], float("nan"))
            if case == "duplicate":
                payload[asset["bufferViews"][indices]["byteOffset"] + 1] = 0
            if case == "wrong-type":
                document["accessors"][dense] = sparse_base
                document["accessors"][dense]["type"] = "VEC2"
            path = Path(folder, case + ".glb")
            path.write_bytes(wire(document, payload))
            subprocess.run([exe, path, "--morph" if case == "valid" else "--reject-morph"], check=True)
    print("Primitive-local morphs, mesh vs. node weights, packed sparse overrides, and three rejected inputs passed.")


if __name__ == "__main__":
    main(*sys.argv[1:])
