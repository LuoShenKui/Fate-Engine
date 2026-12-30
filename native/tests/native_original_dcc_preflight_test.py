"""Synthetic protocol tests; Blender integration is separately documented."""
import importlib.util
import json
import struct
import unittest
from pathlib import Path

MODULE = Path(__file__).resolve().parents[1]/"authoring/character/preflight_original_dcc_glb.py"
spec = importlib.util.spec_from_file_location("dcc_preflight", MODULE)
gate = importlib.util.module_from_spec(spec)
spec.loader.exec_module(gate)


def encode(d, b):
    d["buffers"] = [{"byteLength": len(b)}]
    padded = b+b"\0"*((-len(b))%4)
    j = json.dumps(d).encode()
    j += b" "*((-len(j))%4)
    return (struct.pack("<4s4I", b"glTF", 2, 28+len(j)+len(padded), len(j), 0x4e4f534a)
            + j + struct.pack("<2I", len(padded), 0x004e4942) + padded)


def fixture(n=3):
    d = {"asset": {"version": "2.0"}, "nodes": [{"name": "Fate_Head"}],
         "skins": [{"joints": [0]}], "materials": [{"name": "Fate_BaseBody_Neutral"},
                    {"name": "Fate_Original_Pleated_Skirt"}],
         "meshes": [], "bufferViews": [], "accessors": []}
    b = bytearray()
    def add(rows, ctype, kind, *, view_only=False):
        while len(b)%4:
            b.append(0)
        at = len(b)
        fmt = "<"+gate.COMPONENTS[ctype]*gate.SHAPES[kind]
        b.extend(b"".join(struct.pack(fmt,*r) for r in rows))
        vi = len(d["bufferViews"])
        d["bufferViews"].append({"buffer": 0, "byteOffset": at, "byteLength":len(b)-at})
        if view_only:
            return vi
        ai = len(d["accessors"])
        d["accessors"].append({"bufferView":vi, "componentType":ctype,
                               "count":len(rows),"type":kind})
        return ai
    for m, name in enumerate((gate.BODY, gate.SKIRT)):
        attr = {"POSITION": add([(float(i),float(i%2),float(m)) for i in range(n)],5126,"VEC3"),
                "NORMAL": add([(0,0,1)]*n,5126,"VEC3"),
                "JOINTS_0": add([(0,0,0,0)]*n,5121,"VEC4"),
                "WEIGHTS_0": add([(1,0,0,0)]*n,5126,"VEC4")}
        delta_ix = add([(0,),(n-1,)],5121,"SCALAR",view_only=True)
        delta_v = add([(.01,0,0)]*2,5126,"VEC3",view_only=True)
        target = len(d["accessors"])
        d["accessors"].append({"componentType": 5126, "type": "VEC3", "count": n,
            "sparse":{"count":2,"indices":{"bufferView":delta_ix,"componentType":5121},
                      "values":{"bufferView":delta_v}}})
        p = {"attributes":attr, "material":m,
             "indices":add([(0,),(1,),(2,)],5123,"SCALAR"),"targets":[{"POSITION":target}]}
        d["meshes"].append({"name":name,"primitives":[p],"extras":{"targetNames":["FATE_ID_Test"]}})
        d["nodes"].append({"name":name,"skin":0,"mesh":m})
    return d,b


def one(d,b):
    return gate.report(encode(d,b))


class Tests(unittest.TestCase):
    def reject(self,d,b,code):
        r = one(d,b)
        self.assertFalse(r["checks_pass"],r)
        self.assertIn(code,{x["code"] for x in r["issues"]},r)
        self.assertFalse(r["native_loader_verified"])
        self.assertFalse(r["native_cook_verified"])
        self.assertFalse(r["visual_accepted"])

    def test_two_independent_topology_sizes(self):
        for n in (3,7):
            d,b = fixture(n)
            r = one(d,b)
            self.assertTrue(r["checks_pass"],r)
            self.assertEqual(r["inventory"]["vertices"],2*n)
            self.assertEqual(r["inventory"]["morph_bindings"],2)
            self.assertFalse(r["native_cook_verified"])

    def test_missing_rig(self):
        d,b = fixture()
        d["skins"] = []
        for n in d["nodes"]:
            n.pop("skin",None)
        self.reject(d,b,"missing_skin")

    def test_expression_not_static_identity(self):
        d,b = fixture()
        d["meshes"][0]["extras"]["targetNames"] = ["Original_Blink"]
        self.reject(d,b,"dynamic_morphs")

    def test_wrong_joint_weights(self):
        d,b = fixture()
        a = d["accessors"][d["meshes"][0]["primitives"][0]["attributes"]["WEIGHTS_0"]]
        off = d["bufferViews"][a["bufferView"]]["byteOffset"]
        struct.pack_into("<f",b,off,.5)
        self.reject(d,b,"primitive_invalid")

    def test_wrong_joint_index(self):
        d,b = fixture()
        a = d["accessors"][d["meshes"][0]["primitives"][0]["attributes"]["JOINTS_0"]]
        off = d["bufferViews"][a["bufferView"]]["byteOffset"]
        b[off]=1
        self.reject(d,b,"primitive_invalid")

    def test_sparse_duplicate_index(self):
        d,b = fixture()
        ai = d["meshes"][0]["primitives"][0]["targets"][0]["POSITION"]
        vi = d["accessors"][ai]["sparse"]["indices"]["bufferView"]
        off = d["bufferViews"][vi]["byteOffset"]
        b[off+1] = 0
        self.reject(d,b,"primitive_invalid")

    def test_accessor_crosses_view(self):
        d,b = fixture()
        a = d["accessors"][d["meshes"][0]["primitives"][0]["attributes"]["POSITION"]]
        d["bufferViews"][a["bufferView"]]["byteLength"] -= 4
        self.reject(d,b,"primitive_invalid")

    def test_multi_material_mesh(self):
        d,b = fixture()
        p = d["meshes"][0]["primitives"]
        p.append(dict(p[0]))
        self.reject(d,b,"multiple_primitives")

    def test_nonphysical_name(self):
        d,b = fixture()
        d["nodes"][1]["name"]="Unretargeted_Body"
        self.reject(d,b,"missing_body_skirt")

    def test_animation_target(self):
        d,b = fixture()
        d["animations"]=[{"channels":[{"target":{"path":"weights"}}]}]
        self.reject(d,b,"animated_weights")

    def test_malformed_container(self):
        r = gate.report(b"not a GLB")
        self.assertFalse(r["checks_pass"])
        self.assertEqual(r["issues"][0]["code"],"invalid_glb")

if __name__=="__main__":
    unittest.main()
