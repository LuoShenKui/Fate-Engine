#!/usr/bin/env python3
"""Make a throwaway Shino GLB with distinct color accessors on shared skinned streams."""
from hashlib import sha256
from pathlib import Path
from struct import pack, unpack_from
import argparse
import json

SOURCE_HASH = "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"
BANGS = "F00_000_Hair_00_HAIR_01"
SIDE = "F00_000_Hair_00_HAIR_02"


def generate(source: Path, output: Path):
    original = source.read_bytes()
    assert sha256(original).hexdigest() == SOURCE_HASH
    magic, version, size, js_size, js_kind = unpack_from("<4sIIII", original)
    assert (magic, version, size, js_kind) == (b"glTF", 2, len(original), 0x4E4F534A)
    gltf = json.loads(original[20:20 + js_size])
    bin_size, bin_kind = unpack_from("<II", original, 20 + js_size)
    assert bin_kind == 0x004E4942 and bin_size == len(original) - 28 - js_size
    assert len(gltf["buffers"]) == 1 and "uri" not in gltf["buffers"][0]
    declared = gltf["buffers"][0]["byteLength"]
    payload = bytearray(original[28 + js_size:][:declared])
    groups = {BANGS: [], SIDE: []}
    for mesh in gltf["meshes"]:
        for primitive in mesh["primitives"]:
            name = gltf["materials"][primitive["material"]]["name"]
            if name in groups:
                assert "COLOR_0" not in primitive["attributes"]
                groups[name].append(primitive["attributes"])
    assert all(groups.values())
    # Both material slots really share all of the original stream accessors, so
    # differing results cannot be obtained unless COLOR_0 is in the cache key.
    original_bangs = {tuple(sorted(a.items())) for a in groups[BANGS]}
    original_side = {tuple(sorted(a.items())) for a in groups[SIDE]}
    assert len(original_bangs) == 1 and original_bangs == original_side
    count = gltf["accessors"][groups[BANGS][0]["POSITION"]]["count"]
    def append_view(encoded, **options):
        payload.extend(bytes((-len(payload)) % 4))
        view = len(gltf["bufferViews"])
        gltf["bufferViews"].append({"buffer": 0, "byteOffset": len(payload),
                                    "byteLength": len(encoded), **options})
        payload.extend(encoded)
        return view

    for name, alpha in ((BANGS, 0), (SIDE, 255)):
        accessor = {"componentType": 5121, "normalized": True, "count": count, "type": "VEC4"}
        if name == SIDE:
            # Base RGBA is interleaved. Two tightly packed sparse values replace
            # the low alpha at indices 0 and 2. Both must decode to full width.
            base = bytearray(bytes((255, 255, 255, alpha, 0, 0, 0, 0)) * count)
            base[3] = base[19] = 0
            accessor["bufferView"] = append_view(base, target=34962, byteStride=8)
            accessor["sparse"] = {
                "count": 2,
                "indices": {"bufferView": append_view(pack("<HH", 0, 2)), "componentType": 5123},
                "values": {"bufferView": append_view(bytes((255, 255, 255, 255)) * 2)},
            }
        else:
            accessor["bufferView"] = append_view(bytes((255, 255, 255, alpha)) * count, target=34962)
        index = len(gltf["accessors"])
        gltf["accessors"].append(accessor)
        for primitive in groups[name]:
            primitive["COLOR_0"] = index
    gltf["buffers"][0]["byteLength"] = len(payload)
    js = json.dumps(gltf, separators=(",", ":")).encode()
    js += b" " * ((-len(js)) % 4)
    payload.extend(bytes((-len(payload)) % 4))
    result = (pack("<4sIIII", b"glTF", 2, 28 + len(js) + len(payload), len(js), 0x4E4F534A)
              + js + pack("<II", len(payload), 0x004E4942) + payload)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(result)
    print(f"Source SHA-256: {SOURCE_HASH}. Output SHA-256: {sha256(result).hexdigest()}.")
    print(f"Two distinct COLOR_0 normalized U8 VEC4 accessors share {count} original vertices: "
          f"{len(groups[BANGS])} bang primitives have alpha 0 and {len(groups[SIDE])} side primitives have alpha 255.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    generate(args.source, args.output)
