#!/usr/bin/env python3
"""Add one named diagnostic shape to a disposable, pinned Shino project."""
from hashlib import sha256
import json
from pathlib import Path
import struct
import sys

FACE = "F00_000_00_Face_00_SKIN"
TARGET = "Camera render diagnostic"
SECOND = "Camera editor second diagnostic"


def digest(data):
    return sha256(data).hexdigest()


def save(path, data):
    data = json.dumps(data, separators=(",", ":"), ensure_ascii=False).encode()
    path.write_bytes(data)
    return digest(data)


def main(path):
    project = json.loads(path.read_bytes())
    base = path.parent
    character = project["character"]
    manifest = json.loads((base / character["asset_manifest"]).read_bytes())
    source = (base / manifest["runtime"]["entry"]).read_bytes()
    profile = json.loads((base / character["material_profile"]["path"]).read_bytes())
    if digest(source) != manifest["runtime"]["sha256"]:
        raise ValueError("Expected a verified input mesh")
    json_len = struct.unpack_from("<I", source, 12)[0]
    asset = json.loads(source[20:20+json_len])
    data = bytearray(source[28+json_len:28+json_len+asset["buffers"][0]["byteLength"]])
    face_index, = [i for i, material in enumerate(asset["materials"]) if material.get("name") == FACE]
    changed = set()
    deltas = {}

    def delta(count, x, y):
        key = (count, x, y)
        if key not in deltas:
            data.extend(bytes(-len(data) % 4))
            offset = len(data)
            data.extend(struct.pack("<3f", x, y, 0) * count)
            view = len(asset["bufferViews"])
            asset["bufferViews"].append(dict(buffer=0, byteOffset=offset, byteLength=len(data)-offset))
            deltas[key] = len(asset["accessors"])
            asset["accessors"].append(dict(bufferView=view, componentType=5126, count=count,
                                           type="VEC3", min=[x,y,0], max=[x,y,0]))
        return deltas[key]

    for i, mesh in enumerate(asset["meshes"]):
        primitives = mesh["primitives"]
        if not any(p.get("material") == face_index for p in primitives):
            continue
        adds_at = len(primitives[0].get("targets", []))
        extras = mesh.setdefault("extras", {})
        names = extras.setdefault("targetNames", [f"existing-{j}" for j in range(adds_at)])
        if len(names) != adds_at or TARGET in names or SECOND in names:
            raise ValueError("Unexpected existing target names in chosen mesh")
        names.extend([TARGET,SECOND])
        if "weights" in mesh:
            mesh["weights"].extend([0,0])
        changed.add(i)
        for primitive in primitives:
            accessor = asset["accessors"][primitive["attributes"]["POSITION"]]
            active = primitive.get("material") == face_index
            primitive.setdefault("targets", []).extend([dict(POSITION=delta(accessor["count"], .024 if active else 0, 0)),
                                                        dict(POSITION=delta(accessor["count"], 0, .018 if active else 0))])
    if not changed:
        raise ValueError("No Face mesh in verified render asset")
    for node in asset["nodes"]:
        if node.get("mesh") in changed and "weights" in node:
            node["weights"].extend([0,0])
    asset["buffers"][0]["byteLength"] = len(data)
    encoded = json.dumps(asset, separators=(",", ":"), ensure_ascii=False).encode()
    encoded += b" " * (-len(encoded) % 4)
    data.extend(bytes(-len(data) % 4))
    blob = struct.pack("<4sII", b"glTF", 2, 28+len(encoded)+len(data))
    blob += struct.pack("<I4s", len(encoded), b"JSON") + encoded
    blob += struct.pack("<I4s", len(data), b"BIN\0") + data
    (base / "camera-morph.vrm").write_bytes(blob)
    manifest["runtime"].update(entry="camera-morph.vrm", sha256=digest(blob))
    save(base / "camera-morph.asset.json", manifest)
    profile["materials"][FACE]["camera_morph"] = dict(
        target=TARGET, head="J_Bip_C_Head", yaw_degrees=50,
        pitch_degrees=15, yaw_radius_degrees=20, pitch_radius_degrees=15, peak_weight=1)
    look_digest = save(base / "camera-morph.material.json", profile)
    character.update(asset_manifest="camera-morph.asset.json",
                     material_profile=dict(path="camera-morph.material.json", sha256=look_digest))
    save(base / "camera-morph.project.json", project)


if __name__ == "__main__":
    main(Path(sys.argv[1]))
