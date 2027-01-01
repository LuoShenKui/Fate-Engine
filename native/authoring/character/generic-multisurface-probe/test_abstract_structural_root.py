"""Pure independent abstract fixture only; no actual Blender bytes opened."""
import copy
import unittest

from make_generic_multisurface_probe import make
from test_generic_multisurface_raw import witness,decode,encode,attrs,write_row
from normalize_abstract_structural_root import (
    ROOT,CHILD,RIG,derive,check_derivative,encoded,glb_document,inverse_rigid)
from verify_generic_multisurface_glb import sha,verify,local,multiply,close

# Independently authored nonidentity proper structural root. Retained
# trunk and all children world transforms remain those of original witness.
# Inverse(root) * known trunk world gives the expected compensated local.
ROOT_WORLD=[0,1,0,0,-1,0,0,0,0,0,1,0,0,0,0,1]
EXPECTED_TRUNK_LOCAL=[0,-1,0,0,1,0,0,0,0,0,1,0,1,0,0,1]

def fixture():
    w=witness(True)
    for n in w["nodes"]:
        if n["node"]=="rig":n["node"]=RIG
        if n["node"]==ROOT:n["world"]=ROOT_WORLD.copy()
        if n["node"] in ("surface:body","surface:left","surface:right"):n["parent"]=None
    # Source witness is specified independently; no values read from GLB.
    w["source_sha256"]=sha(encoded({"nodes":w["nodes"],"surfaces":w["surfaces"]}))
    d,b=decode(make(True))
    d["nodes"][8]["name"]=RIG
    d["nodes"][8]["children"]=[5] # exact stock reparented trunk
    d["nodes"][3].pop("children")
    d["scenes"][0]["nodes"]=[8,3,6,0]
    d["skins"][0].pop("skeleton")
    # Simulate a stock exporter omitting one structural source node only.
    d["nodes"].pop(2)
    remap=lambda j:j-1 if j>2 else j
    for n in d["nodes"]:
        if "children" in n:n["children"]=[remap(j) for j in n["children"]]
    d["scenes"][0]["nodes"]=[remap(j) for j in d["scenes"][0]["nodes"]]
    d["skins"][0]["joints"]=[remap(j) for j in d["skins"][0]["joints"]]
    return encode(d,b),encoded(w)

class Restore(unittest.TestCase):
    def run_derive(self,raw,w):return derive(raw,w,sha(raw),sha(w))
    def raw_bad(self,mutate):
        raw,w=fixture();d,b=decode(raw);mutate(d,b)
        with self.assertRaises(ValueError):self.run_derive(encode(d,b),w)
    def witness_bad(self,mutate):
        raw,wr=fixture()
        import json
        w=json.loads(wr);mutate(w)
        with self.assertRaises(ValueError):self.run_derive(raw,encoded(w))
    def test_positive_strict_original_failed_derivative_exact(self):
        raw,w=fixture()
        with self.assertRaisesRegex(ValueError,"Actual exact node inventory"):verify(raw,w,sha(raw),sha(w))
        candidate,r=self.run_derive(raw,w);proof=check_derivative(candidate,w,r)
        self.assertTrue(proof["raw_source_witness_matched"])
        self.assertFalse(r["stock_original_strict_pass"]);self.assertTrue(r["stock_projected_comparison_only"])
        self.assertFalse(r["production_admitted"]);self.assertFalse(proof["native_import_verified"])
        original,ob=glb_document(raw);derived,db=glb_document(candidate)
        self.assertEqual(ob,db);self.assertEqual(r["preserved_bin_sha256"],sha(ob))
        self.assertEqual(r["retained_world_max_abs"],0);self.assertEqual(r["restored_root_world_max_abs"],0)
        self.assertEqual({k:v for k,v in original.items() if k!="nodes"},{k:v for k,v in derived.items() if k!="nodes"})
        n=derived["nodes"]
        self.assertEqual(n[-1]["name"],ROOT);self.assertEqual(n[-1]["matrix"],ROOT_WORLD)
        c=next(q for q in n if q["name"]==CHILD);self.assertEqual(c["matrix"],EXPECTED_TRUNK_LOCAL)
        self.assertTrue(close(multiply(n[-1]["matrix"],c["matrix"]),[1,0,0,0,0,1,0,0,0,0,1,0,0,1,0,1]))
        again,rr=self.run_derive(raw,w);self.assertEqual(again,candidate);self.assertEqual(rr,r)
        self.assertEqual(check_derivative(again,w,rr),proof)
    def test_pins(self):
        raw,w=fixture()
        for a,b in (("0"*64,sha(w)),(sha(raw),"0"*64)):
            with self.assertRaises(ValueError):derive(raw,w,a,b)
    def test_stock_wrong_missing_or_extra(self):
        self.raw_bad(lambda d,b:d["nodes"][0].update(name=ROOT))
        self.raw_bad(lambda d,b:d["nodes"].append({"name":"unexpected"}))
        self.raw_bad(lambda d,b:next(x for x in d["nodes"] if x["name"]==RIG).update(children=[]))
        self.raw_bad(lambda d,b:next(x for x in d["nodes"] if x["name"]==RIG).update(children=[0]))
    def test_witness_wrong_structure(self):
        self.witness_bad(lambda w:next(n for n in w["nodes"] if n["node"]==ROOT).update(kind="deform"))
        self.witness_bad(lambda w:next(n for n in w["nodes"] if n["node"]==ROOT).update(parent=None))
        self.witness_bad(lambda w:next(n for n in w["nodes"] if n["node"]==CHILD).update(parent="rig"))
        self.witness_bad(lambda w:next(n for n in w["nodes"] if n["node"]=="joint:branch").update(parent="root"))
        self.witness_bad(lambda w:next(n for n in w["nodes"] if n["node"]==ROOT).update(world=[0]*16))
        self.witness_bad(lambda w:next(n for n in w["nodes"] if n["node"]==ROOT)["world"].__setitem__(1,1.000005))
        self.witness_bad(lambda w:w["surfaces"][0]["palette"].append("root"))
    def test_retained_transform_disagreement(self):
        self.raw_bad(lambda d,b:next(n for n in d["nodes"] if n["name"]==CHILD).update(translation=[0,1.01,0]))
        self.witness_bad(lambda w:next(n for n in w["nodes"] if n["node"]=="joint:branch")["world"].__setitem__(12,.01))
    def test_projected_preflight_still_checks_geometry_weights_skin(self):
        self.raw_bad(lambda d,b:write_row(d,b,attrs(d,0)["WEIGHTS_0"],"4f",(.75,0,0,0)))
        self.raw_bad(lambda d,b:write_row(d,b,attrs(d,0)["POSITION"],"3f",(0,.125,0)))
        self.raw_bad(lambda d,b:d["skins"][0]["joints"].__setitem__(0,0))
        self.raw_bad(lambda d,b:d["materials"][0].update(alphaMode="BLEND"))
        self.raw_bad(lambda d,b:write_row(d,b,d["skins"][0]["inverseBindMatrices"],"16f",[1,0,0,0,0,1,0,0,0,0,1,0,5,0,0,1]))
    def test_already_normalized_refused_and_no_fake_derivative_pass(self):
        raw,w=fixture();c,p=self.run_derive(raw,w)
        with self.assertRaises(ValueError):self.run_derive(c,w)
        d,b=decode(c);d["nodes"][-1]["matrix"][12]=.25;t=encode(d,b)
        # A forged updated derivative hash still cannot bypass raw comparison.
        forged=copy.deepcopy(p);forged["derivative_glb_sha256"]=sha(t)
        with self.assertRaises(ValueError):check_derivative(t,w,forged)

if __name__=="__main__":unittest.main()
