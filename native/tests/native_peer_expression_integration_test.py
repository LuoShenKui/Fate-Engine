"""Exercise signed static identity, authored expression v3 and peer transaction together."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile
import zlib

from native_original_authored_expression_test import build, wire
from native_editor_doorless_play_test import stage
from native_editor_bind_character_test import add_character, renderable_rig


def sha(data):
    return hashlib.sha256(data).hexdigest()


def variant(overlap):
    doc, buf = build()
    face = doc["meshes"][2]["primitives"][0]

    def add(rows, component, kind):
        index = len(doc["accessors"])
        while len(buf) % 4:
            buf.append(0)
        start = len(buf)
        fmt = {5121: "B", 5123: "H", 5126: "f"}[component] * {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}[kind]
        buf.extend(b"".join(struct.pack("<" + fmt, *row) for row in rows))
        view = len(doc["bufferViews"])
        doc["bufferViews"].append(dict(buffer=0, byteOffset=start, byteLength=len(buf) - start))
        doc["accessors"].append(dict(bufferView=view, count=len(rows), type=kind, componentType=component))
        return index

    # Three disconnected triangles: blink, smile, and static identity. The
    # negative moves the identity onto the blink triangle (not merely the same
    # mesh), testing the native identity composition guard.
    pos = [(i * .1 + x, y, 0) for i in range(3) for x, y in ((0, 0), (.03, 0), (0, .03))]
    face["attributes"] = dict(POSITION=add(pos, 5126, "VEC3"), NORMAL=add([(0, 0, 1)] * 9, 5126, "VEC3"),
                              TEXCOORD_0=add([(.1, .1), (.9, .1), (.1, .9)] * 3, 5126, "VEC2"),
                              JOINTS_0=add([(0, 0, 0, 0)] * 9, 5121, "VEC4"), WEIGHTS_0=add([(1, 0, 0, 0)] * 9, 5126, "VEC4"))
    face["indices"] = add([(i,) for i in range(9)], 5123, "SCALAR")

    def delta(i, value):
        rows = [(0., 0., 0.)] * 9
        rows[i] = value
        return {"POSITION": add(rows, 5126, "VEC3")}

    face["targets"] = [delta(1 if overlap else 6, (.001, 0, 0)), delta(0, (0, .002, 0)), delta(3, (.002, 0, 0))]
    return wire(doc, buf)


def png():
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body) & 0xffffffff)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", 1, 1, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(b"\x00\x80\x80\x80")) + chunk(b"IEND", b""))


def main(exe, source):
    exe, source = Path(exe).resolve(), Path(source).resolve()
    with tempfile.TemporaryDirectory(prefix="fate-peer-expression-") as td:
        root = Path(td)
        project, recipe = stage(root, source)
        first = add_character(project, "rigged", renderable_rig((project.parent / "skinned_triangle.glb").read_bytes()))
        payload, bad = variant(False), variant(True)
        peer = add_character(project, "expr", payload, "expr.glb")
        bad_peer = add_character(project, "expr-overlap", bad, "expr-overlap.glb")
        folder = project.parent / "characters"
        img = png()
        (folder / "face.png").write_bytes(img)
        mat = folder / "expr.material.json"
        mat.write_text(json.dumps({"version": 1, "materials": {
            "Fate_BaseBody_Neutral": {"semantic": "Skin"}, "Fate_Original_Pleated_Skirt": {"semantic": "Cloth"},
            "Fate_Head_Skin": {"semantic": "Skin", "region": "Face", "face_field": {
                "head": "Fate_Head", "softness": .1, "seam": .1, "shadow": .2, "light": .8,
                "png": "face.png", "sha256": sha(img)}}}}))
        ids = []
        for name, data in [("expr.identity.json", payload), ("expr-overlap.identity.json", bad)]:
            path = folder / name
            path.write_text(json.dumps({"version": 1, "asset_sha256": sha(data),
                                       "shapes": [{"mesh": 2, "target": "FATE_ID_Test", "weight": .75}]}))
            ids.append(path)
        immutable = {path: path.read_bytes() for path in folder.iterdir() if path.is_file()}
        recipe_bytes = recipe.read_bytes()
        rel = lambda p: p.relative_to(project.parent).as_posix()
        subprocess.run([str(exe), str(project), first, peer, rel(mat), sha(mat.read_bytes()), rel(ids[0]),
                        sha(ids[0].read_bytes()), bad_peer, rel(ids[1]), sha(ids[1].read_bytes())], check=True)
        assert recipe.read_bytes() == recipe_bytes
        assert all(path.read_bytes() == original for path, original in immutable.items())


if __name__ == "__main__":
    main(*sys.argv[1:])
