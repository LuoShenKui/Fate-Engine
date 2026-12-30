"""Non-mutating DCC-to-Fate intake gate for an independently authored GLB.

This checks a strict subset of the current original native cooker contract,
not cgltf, identity, physical compatibility, provenance, or art acceptance.
No legacy vertex indices, procedural head topology, or asset signatures are
created here. Keep the original Blender artwork and use this report before
attempting the real signed project loader/CookOriginalCharacterProject.
"""
import argparse
import hashlib
import json
import math
import struct
import sys
from pathlib import Path

LIMIT = 64 * 1024 * 1024
STATIC_PREFIXES = ("FATE_ID_", "FATE_BODY_DRAFT_", "FATE_EYE_DRAFT_")
EXPRESSION_TARGETS = {"blink": "FATE_EXP_Blink", "smile": "FATE_EXP_Smile"}
BODY = "Fate_BaseBody_v01"
SKIRT = "Fate_Original_Pleated_Skirt"
SHAPES = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}
COMPONENTS = {5121: "B", 5123: "H", 5125: "I", 5126: "f"}


def expect(ok, message):
    if not ok:
        raise ValueError(message)


def array_item(arr, i, label):
    expect(type(i) is int and 0 <= i < len(arr), f"{label}: invalid index")
    return arr[i]


def uint(n, label):
    expect(type(n) is int and n >= 0, f"{label}: expected nonnegative integer")
    return n


class GLB:
    def __init__(self, raw):
        expect(28 <= len(raw) <= LIMIT, "GLB size outside original cooker budget")
        magic, version, length, jsize, jtype = struct.unpack_from("<4s4I", raw)
        expect(magic == b"glTF" and version == 2 and length == len(raw),
               "Invalid GLB header")
        end = 20 + jsize
        expect(jsize % 4 == 0 and end + 8 <= len(raw) and jtype == 0x4E4F534A,
               "Invalid JSON chunk")
        def no_nonfinite(value):
            raise ValueError(f"Nonfinite JSON value: {value}")
        self.doc = json.loads(raw[20:end], parse_constant=no_nonfinite)
        expect(isinstance(self.doc, dict), "GLB JSON root must be an object")
        length, kind = struct.unpack_from("<2I", raw, end)
        expect(kind == 0x004E4942 and end + 8 + length == len(raw) and length % 4 == 0,
               "Expected single embedded BIN chunk")
        self.buf = memoryview(raw)[end + 8:]
        b = self.doc["buffers"]
        expect(len(b) == 1 and "uri" not in b[0], "Expected a single embedded buffer")
        self.length = uint(b[0]["byteLength"], "buffer byteLength")
        expect(0 <= len(self.buf) - self.length <= 3, "BIN length/padding mismatch")

    def view(self, i):
        v = array_item(self.doc["bufferViews"], i, "bufferView")
        expect(v["buffer"] == 0, "External/nonprimary buffer view")
        off = uint(v.get("byteOffset", 0), "bufferView offset")
        size = uint(v["byteLength"], "bufferView length")
        expect(off <= self.length and size <= self.length - off, "bufferView out of bounds")
        return v, off, size

    def accessor(self, i, kind, allowed, *, morph=False):
        a = array_item(self.doc["accessors"], i, "accessor")
        c = a["componentType"]
        expect(a["type"] == kind and c in allowed and not a.get("normalized")
               and (morph or "sparse" not in a), f"Unsupported {kind} accessor encoding")
        n = uint(a["count"], "accessor count")
        expect(0 < n <= 12_000_000, "Accessor count outside budget")
        def read_rows(descriptor, count, component, width, *, packed=False):
            v, start, size = self.view(descriptor["bufferView"])
            fmt = struct.Struct("<" + COMPONENTS[component] * width)
            off = uint(descriptor.get("byteOffset", 0), "accessor offset")
            stride = uint(v.get("byteStride", fmt.size), "accessor stride")
            expect(not packed or "byteStride" not in v, "Sparse accessor must be tightly packed")
            expect(stride >= fmt.size and off + (count-1)*stride + fmt.size <= size,
                   "Accessor reads outside its bufferView")
            unit = struct.calcsize(COMPONENTS[component])
            expect((start+off) % unit == 0 and stride % unit == 0, "Accessor alignment")
            return (fmt.unpack_from(self.buf, start + off + j*stride) for j in range(count))

        if "bufferView" in a:
            rows = read_rows(a, n, c, SHAPES[kind])
        else:
            expect(morph and "sparse" in a and a.get("byteOffset", 0) == 0,
                   "Dense base accessor required")
            rows = ((0.,)*SHAPES[kind] for _ in range(n))
        if "sparse" in a:
            sp = a["sparse"]
            count = uint(sp["count"], "sparse count")
            ic = sp["indices"]["componentType"]
            expect(0 < count <= n and ic in (5121,5123,5125), "Invalid sparse index/count")
            indices = [v[0] for v in read_rows(sp["indices"], count, ic, 1, packed=True)]
            expect(all(x < n for x in indices) and
                   all(a < b for a,b in zip(indices, indices[1:])),
                   "Sparse indices must be sorted, unique, and in range")
            replacements = dict(zip(indices, read_rows(sp["values"], count, c, SHAPES[kind], packed=True)))
            rows = (replacements.get(j, row) for j, row in enumerate(rows))
        return n, c, rows


def authored_expression_layout(doc):
    """The only extension accepted by the original cook is semantic v3."""
    if doc.get("extensionsRequired"):
        raise ValueError("Required GLB extensions are unsupported")
    if not doc.get("extensionsUsed") and not doc.get("extensions"):
        return set()
    expect(doc.get("extensionsUsed") == ["FATE_npr_expression"] and
           set(doc.get("extensions", {})) == {"FATE_npr_expression"},
           "Expected only authored Fate expression extension")
    ext = doc["extensions"]["FATE_npr_expression"]
    expect(isinstance(ext, dict) and set(ext) == {"version", "expressions"}
           and type(ext["version"]) is int and ext["version"] == 3,
           "Only independently authored version 3 is accepted by input cook")
    groups = ext["expressions"]
    expect(isinstance(groups, dict) and groups and groups.keys() <= EXPRESSION_TARGETS.keys(),
           "Expected named blink/smile expression groups")
    binds = set()
    for id, group in groups.items():
        expect(isinstance(group, list) and 0 < len(group) <= 64, "Invalid expression group size")
        for b in group:
            expect(isinstance(b, dict) and set(b) == {"node", "target"}
                   and b["target"] == EXPRESSION_TARGETS[id] and isinstance(b["node"], str)
                   and 0 < len(b["node"]) <= 128, "Invalid semantic expression bind")
            key = (b["node"], b["target"])
            expect(key not in binds, "Duplicate semantic expression bind")
            binds.add(key)
    return binds


def report(raw):
    result = {"schema": 1, "asset_sha256": hashlib.sha256(raw).hexdigest(), "checks_pass": False,
              "native_loader_verified": False, "native_cook_verified": False,
              "visual_accepted": False, "issues": [], "inventory": {}}
    issues = result["issues"]
    def issue(code, detail):
        issues.append({"code": code, "detail": detail})
    try:
        asset = GLB(raw)
        d = asset.doc
        meshes = d["meshes"]
        nodes = d["nodes"]
        skins = d.get("skins", [])
        mats = d.get("materials", [])
        images = d.get("images", [])
        inv = result["inventory"]
        inv.update(meshes=len(meshes), nodes=len(nodes), skins=len(skins), materials=len(mats),
                   images=len(images), primitives=sum(len(m["primitives"]) for m in meshes),
                   morph_bindings=0, dynamic_or_unknown_morph_bindings=0, authored_expression_bindings=0,
                   vertices=0, triangles=0)
        expect(0 < len(nodes) <= 65536 and len(meshes) <= 4096
               and len(mats) <= 4096 and len(skins) <= 4096 and len(images) <= 1024,
               "Asset structure outside native limits")
        try:
            expected_expression_binds = authored_expression_layout(d)
        except ValueError as e:
            issue("extensions", str(e))
            expected_expression_binds = set()
        actual_expression_binds = set()
        if not skins:
            issue("missing_skin", "No skeletal palette; static art is not a rigged Fate character")
        if not any(n.get("name") == "Fate_Head" for n in nodes):
            issue("missing_head_bone", "Missing Fate_Head name; explicit binding/rigging required")
        for s in skins:
            joints = s["joints"]
            expect(joints and len(joints) == len(set(joints)), "Invalid skin palette")
            for j in joints:
                array_item(nodes, j, "skin joint")
            if "inverseBindMatrices" in s:
                n, _, values = asset.accessor(s["inverseBindMatrices"], "MAT4", [5126])
                expect(n == len(joints) and all(all(map(math.isfinite, r)) for r in values),
                       "Invalid inverse bind matrix")
        if skins and not any(nodes[j].get("name") == "Fate_Head" for s in skins for j in s["joints"]):
            issue("head_not_joint", "Fate_Head must be a joint in a skin, not merely a named node")
        for i, im in enumerate(images):
            mime = im.get("mimeType")
            expect("uri" not in im and mime in ("image/png", "image/jpeg"),
                   f"Image {i} not embedded PNG/JPEG")
            _, off, size = asset.view(im["bufferView"])
            signature = b"\x89PNG\r\n\x1a\n" if mime == "image/png" else b"\xff\xd8\xff"
            expect(size >= len(signature) and bytes(asset.buf[off:off+len(signature)]) == signature,
                   f"Image {i} signature mismatch")
        for anim in d.get("animations", []):
            if any(c["target"]["path"] == "weights" for c in anim["channels"]):
                issue("animated_weights", "Legacy Cook would discard animated morphs")
        mesh_nodes = {i: [] for i in range(len(meshes))}
        for n in nodes:
            if "mesh" in n:
                array_item(meshes, n["mesh"], "node mesh")
                mesh_nodes[n["mesh"]].append(n)
        physical = {}
        for i, m in enumerate(meshes):
            bound = mesh_nodes[i]
            label = m.get("name", f"mesh[{i}]")
            if len(bound) != 1:
                issue("mesh_node_mapping", f"{label}: expected exactly one owning node, got {len(bound)}")
            node = bound[0] if len(bound) == 1 else {}
            skin = array_item(skins, node["skin"], "node skin") if "skin" in node else None
            if skin is None:
                issue("unskinned_mesh", label)
            ps = m["primitives"]
            if len(ps) != 1:
                issue("multiple_primitives", f"{label}: split material primitives into unique mesh nodes")
            for p in ps:
                attr = p["attributes"]
                targets = p.get("targets", [])
                inv["morph_bindings"] += len(targets)
                names = m.get("extras", {}).get("targetNames", [])
                if len(names) != len(targets) or len(set(names)) != len(names):
                    issue("morph_catalog", f"{label}: target names missing, duplicate, or count mismatch")
                dynamic = [t for t in names if not isinstance(t, str) or not t.startswith(STATIC_PREFIXES)]
                inv["dynamic_or_unknown_morph_bindings"] += len(dynamic)
                rejected = []
                for t in dynamic:
                    bind = (node.get("name"), t)
                    if bind in expected_expression_binds:
                        if bind in actual_expression_binds or node.get("name") in (BODY, SKIRT):
                            issue("expression_binding", f"{label}: duplicate or physical role expression")
                        actual_expression_binds.add(bind)
                        inv["authored_expression_bindings"] += 1
                        index = names.index(t)
                        if index >= len(targets) or set(targets[index]) != {"POSITION"} or any(
                            len(weights) != len(names) or weights[index] != 0
                            for weights in (m.get("weights", [0]*len(names)), node.get("weights", [0]*len(names)))):
                            issue("expression_binding", f"{label}: expression requires neutral position-only target")
                    else:
                        rejected.append(t)
                if rejected:
                    issue("dynamic_morphs", f"{label}: cook requires explicit authored expression binding: {rejected}")
                try:
                    expect(p.get("mode", 4) == 4, "Expected TRIANGLES")
                    n, _, positions = asset.accessor(attr["POSITION"], "VEC3", [5126])
                    inv["vertices"] += n
                    expect(all(all(map(math.isfinite, r)) for r in positions), "Nonfinite position")
                    count, _, ix = asset.accessor(p["indices"], "SCALAR", [5121,5123,5125])
                    expect(count % 3 == 0 and all(index[0] < n for index in ix), "Invalid triangle index/count")
                    inv["triangles"] += count//3
                    expect(inv["vertices"] <= 4_000_000 and inv["triangles"] <= 4_000_000, "Geometry budget exceeded")
                    required = {"POSITION", "NORMAL", "JOINTS_0", "WEIGHTS_0"}
                    if not required <= attr.keys() or attr.keys() - (required | {"TEXCOORD_0"}):
                        issue("attribute_layout", f"{label}: missing/unsupported legacy cook stream(s): {sorted(attr)}")
                    mat = array_item(mats, p["material"], "material") if "material" in p else None
                    if mat is None:
                        issue("missing_material", label)
                    for k, typ, allowed in [("NORMAL","VEC3",[5126]), ("TEXCOORD_0","VEC2",[5126]),
                                             ("JOINTS_0","VEC4",[5121,5123]), ("WEIGHTS_0","VEC4",[5126])]:
                        if k not in attr:
                            continue
                        n2, c, rows = asset.accessor(attr[k], typ, allowed)
                        expect(n2 == n, f"{k} count mismatch")
                        if k == "WEIGHTS_0":
                            expect(all(all(math.isfinite(v) and v >= 0 for v in r)
                                       and abs(sum(r) - 1.) <= .02 for r in rows), "Skin weights invalid")
                        elif k == "JOINTS_0":
                            expect(skin is not None and all(all(v < len(skin["joints"]) for v in r) for r in rows),
                                   "Joint index outside skin palette")
                        else:
                            expect(all(all(map(math.isfinite,r)) for r in rows), f"Nonfinite {k}")
                    for target in targets:
                        for k, ai in target.items():
                            expect(k in ("POSITION", "NORMAL", "TANGENT"), "Unsupported morph attribute")
                            n2, _, rows = asset.accessor(ai, "VEC3", [5126], morph=True)
                            expect(n2 == n and all(all(map(math.isfinite,r)) for r in rows), "Morph stream mismatch/nonfinite")
                    node_name = node.get("name")
                    if node_name in (BODY, SKIRT):
                        expect(node_name not in physical, "Duplicate physical node")
                        physical[node_name] = (n, mat, attr, node.get("skin"))
                except (ValueError, KeyError, TypeError, IndexError, struct.error) as e:
                    issue("primitive_invalid", f"{label}: {e}")
        if actual_expression_binds != expected_expression_binds:
            issue("expression_binding", "Authored expression metadata has unresolved bindings")
        if BODY not in physical or SKIRT not in physical:
            issue("missing_body_skirt", "Legacy physical Cook requires authored body and pleated skirt streams")
        else:
            b, s = physical[BODY], physical[SKIRT]
            if b[0] + s[0] >= 65536:
                issue("physical_stream_budget", "Combined body/skirt must fit uint16 index budget")
            if not b[1] or b[1].get("name") != "Fate_BaseBody_Neutral":
                issue("body_material", "Unexpected body material slot")
            if not s[1] or s[1].get("name") != "Fate_Original_Pleated_Skirt":
                issue("skirt_material", "Current physical template expects explicit skirt material")
            if b[3] != s[3] or ("TEXCOORD_0" in b[2]) != ("TEXCOORD_0" in s[2]):
                issue("physical_stream_layout", "Body/skirt must share skin and UV layout")
            if "JOINTS_0" in b[2] and "JOINTS_0" in s[2]:
                if d["accessors"][b[2]["JOINTS_0"]]["componentType"] != d["accessors"][s[2]["JOINTS_0"]]["componentType"]:
                    issue("physical_joint_encoding", "Body and skirt joint accessor encodings differ")
    except (ValueError, KeyError, TypeError, IndexError, struct.error, AttributeError) as e:
        issue("invalid_glb", str(e))
    result["checks_pass"] = not issues
    return result


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("glb", type=Path)
    args = ap.parse_args()
    try:
        with args.glb.open("rb") as f:
            raw = f.read(LIMIT + 1)
        data = report(raw)
        # The bounded read may be incomplete; never mislabel a prefix digest.
        if len(raw) > LIMIT:
            data["asset_sha256"] = None
    except OSError as e:
        print(f"Cannot read input: {e}", file=sys.stderr)
        return 2
    print(json.dumps(data, indent=2, ensure_ascii=False))
    return 0 if data["checks_pass"] else 1


if __name__ == "__main__":
    sys.exit(main())
