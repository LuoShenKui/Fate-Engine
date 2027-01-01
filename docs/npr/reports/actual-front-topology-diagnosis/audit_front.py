#!/usr/bin/env python3
"""Read-only topology comparison of the exact two actual frontal-capture inputs.

No asset generation, texture reads beyond the pinned GLB envelopes, deformation,
mesh transfer, or private reference data. Coordinates are aggregated bounds.
"""
import collections
import hashlib
import json
import math
from pathlib import Path
import struct
import sys

PINS = {
    "fate": "f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d88312bd5d15d785422f1",
    "shino": "4a7c5f7749188d7f20dcdab8c671cb531f776a68ba00e0e9e464658530dea2c2",
}
EPS = 1e-6


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def load(path, expected):
    assert path.is_file() and path.stat().st_size <= 128 * 1024 * 1024
    raw = path.read_bytes()
    assert hashlib.sha256(raw).hexdigest() == expected
    assert struct.unpack_from("<4sII", raw) == (b"glTF", 2, len(raw))
    size, kind = struct.unpack_from("<I4s", raw, 12)
    assert kind == b"JSON"
    g = json.loads(raw[20:20 + size])
    binary, kind = struct.unpack_from("<I4s", raw, 20 + size)
    data = memoryview(raw)[28 + size:]
    assert kind == b"BIN\x00" and binary == len(data) and len(g["buffers"]) == 1
    return g, data


def accessor(doc, index, expected_type):
    g, data = doc
    a = g["accessors"][index]
    v = g["bufferViews"][a["bufferView"]]
    assert a["type"] == expected_type and "sparse" not in a and v["buffer"] == 0
    if expected_type == "VEC3":
        assert a["componentType"] == 5126
        fmt = "<fff"
    else:
        assert expected_type == "SCALAR"
        fmt = "<" + {5121: "B", 5123: "H", 5125: "I"}[a["componentType"]]
    size = struct.calcsize(fmt)
    stride = v.get("byteStride", size)
    offset = v.get("byteOffset", 0) + a.get("byteOffset", 0)
    count = a["count"]
    assert 0 < count <= 100000 and stride >= size and offset >= v.get("byteOffset", 0)
    assert offset + (count - 1) * stride + size <= v.get("byteOffset", 0) + v["byteLength"] <= len(data)
    return [struct.unpack_from(fmt, data, offset + i * stride) for i in range(count)]


def components(adj):
    seen = set()
    out = []
    for start in sorted(adj):
        if start in seen:
            continue
        group = {start}
        seen.add(start)
        stack = [start]
        while stack:
            for nxt in sorted(adj[stack.pop()]):
                if nxt not in seen:
                    seen.add(nxt)
                    group.add(nxt)
                    stack.append(nxt)
        out.append(group)
    return out


def graph(doc, object_name, material_name):
    """Diagnostic positional weld only; no source edits or inferred topology."""
    g, _ = doc
    points, faces, lookup = [], [], {}
    max_weld = 0.0
    matches = 0
    for node in g["nodes"]:
        if node.get("name") != object_name or "mesh" not in node:
            continue
        for prim in g["meshes"][node["mesh"]]["primitives"]:
            if g["materials"][prim["material"]]["name"] != material_name:
                continue
            matches += 1
            assert prim.get("mode", 4) == 4
            xyz = accessor(doc, prim["attributes"]["POSITION"], "VEC3")
            indices = [item[0] for item in accessor(doc, prim["indices"], "SCALAR")]
            assert len(indices) % 3 == 0
            def weld(i):
                nonlocal max_weld
                assert i < len(xyz)
                p = xyz[i]
                assert all(math.isfinite(x) for x in p)
                key = tuple(round(float(x) / EPS) for x in p)
                if key not in lookup:
                    lookup[key] = len(points)
                    points.append(p)
                j = lookup[key]
                max_weld = max(max_weld, math.dist(points[j], p))
                return j
            faces.extend(tuple(weld(i) for i in indices[k:k+3]) for k in range(0, len(indices), 3))
    assert matches and faces and points
    edges = collections.Counter()
    directed = collections.Counter()
    adj = collections.defaultdict(set)
    degenerate = 0
    for face in faces:
        degenerate += len(set(face)) != 3
        for i, j in zip(face, face[1:] + face[:1]):
            edges[tuple(sorted((i, j)))] += 1
            directed[(i, j)] += 1
            adj[i].add(j)
            adj[j].add(i)
    boundary = collections.defaultdict(set)
    for (i, j), n in edges.items():
        if n == 1:
            boundary[i].add(j)
            boundary[j].add(i)
    loops = []
    for loop in components(boundary):
        low = [min(points[i][k] for i in loop) for k in range(3)]
        high = [max(points[i][k] for i in loop) for k in range(3)]
        loops.append({"vertices": len(loop), "degrees": sorted({len(boundary[i]) for i in loop}),
            "bbox_extent_mm": [round((b-a)*1000, 5) for a,b in zip(low,high,strict=True)],
            "vertical_range_m": [round(low[1],6),round(high[1],6)]})
    info = {"welded_positions": len(points), "triangles": len(faces), "connected_components": len(components(adj)),
        "nonmanifold_edges": sum(n > 2 for n in edges.values()), "index_degenerate_triangles": degenerate,
        "boundary_components": sorted(loops,key=lambda r:(r["vertices"],r["vertical_range_m"])),
        "max_positional_weld_delta_m": max_weld}
    return points, boundary, directed, info


def seam(a,b):
    pa,ba,da,_=a;pb,bb,db,_=b
    if not ba or not bb:
        return {"matching_distinct_boundary_vertices":0,"matching_opposite_edges":0,"max_matched_gap_m":None}
    # Radius criterion and mutual-nearest bijection separate from grid weld.
    mapping={}
    gaps=[]
    for i in sorted(ba):
        distance,j=min((math.dist(pa[i],pb[j]),j) for j in bb)
        if distance > EPS:
            continue
        _,back=min((math.dist(pb[j],pa[k]),k) for k in ba)
        if back==i:
            mapping[i]=j
            gaps.append(distance)
    opposite=0
    for i,j in da:
        if i in mapping and j in mapping and j in ba[i] and db[(mapping[j],mapping[i])]==1 and mapping[i] in bb[mapping[j]]:
            opposite+=1
    return {"matching_distinct_boundary_vertices":len(mapping),"matching_opposite_edges":opposite,
        "max_matched_gap_m":max(gaps,default=None)}


def main(fate,shino):
    f=load(fate,PINS["fate"]);s=load(shino,PINS["shino"])
    groups={}
    for label,obj,mat in [
        ("fate_head","Fate_Head_Base_v01","Fate_Head_Skin"),
        ("fate_neck","Fate_Neck_Interface_v01","Fate_Neck_Skin"),
        ("fate_body","Fate_BaseBody_v01","Fate_BaseBody_Neutral"),
        ("fate_upper_lid_L","Fate_EyelidSkin_Upper_L","Fate_Head_Skin"),
        ("fate_lower_lid_L","Fate_EyelidSkin_Lower_L","Fate_Head_Skin"),
        ("fate_eye_L","Fate_Eye_Surface_L","Fate_Eye_Surface"),
        ("fate_mouth_line","Fate_MouthLine","Fate_Mouth_Ink"),
        ("fate_nose_line","Fate_NoseInterior","Fate_Mouth_Ink"),
    ]:groups[label]=graph(f,obj,mat)
    for label,obj,mat in [
        ("shino_face_skin","Face","F00_000_00_Face_00_SKIN"),
        ("shino_body_skin","Body","F00_001_01_Body_00_SKIN"),
        ("shino_mouth_inside","Face","F00_000_00_FaceMouth_00_FACE"),
    ]:groups[label]=graph(s,obj,mat)
    boundaries={name:row[3] for name,row in groups.items()}
    joins={"fate_head_neck":seam(groups["fate_head"],groups["fate_neck"]),
           "fate_neck_body":seam(groups["fate_neck"],groups["fate_body"]),
           "fate_head_eye_L":seam(groups["fate_head"],groups["fate_eye_L"]),
           "fate_head_upper_lid_L":seam(groups["fate_head"],groups["fate_upper_lid_L"]),
           "shino_face_body":seam(groups["shino_face_skin"],groups["shino_body_skin"]),
           "shino_face_mouth_inside":seam(groups["shino_face_skin"],groups["shino_mouth_inside"])}
    assert digest(fate)==PINS["fate"] and digest(shino)==PINS["shino"]
    print(json.dumps({"kind":"fate.actual-frontal-comparison.topology-diagnostic.v1","source_sha256":PINS,
        "scope":"actual pinned runtime POSITION+indices, diagnostic 1um grid weld, mutual-nearest 1um seam; no skinning or authored quad-loop inference",
        "art_accepted":False,"source_bytes_unchanged":True,"roles":boundaries,"seams":joins},sort_keys=True,indent=2))


if __name__ == "__main__":
    assert len(sys.argv)==3
    main(*(Path(p) for p in sys.argv[1:]))
