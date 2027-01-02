import copy,json,struct,unittest
from test_static_inspection_export import fixture
from static_inspection_export import export,encode,sha
from static_inspection_request import canonical
from static_inspection_raw_check import raw_check
from static_inspection_face_ownership import SCHEMA,ATTRIBUTE,derive_ownership,validate_table
def inputs():
    w,m,i=fixture();raw,_=export(w,m,i)
    t={"schema":SCHEMA,"source_sha256":w["source_sha256"],"authored_source_sha256":"c"*64,"evaluated_l2_sha256":w["evaluated_l2_sha256"],"mask_sha256":sha(canonical(m)),"witness_sha256":sha(canonical(w)),"attribute":ATTRIBUTE,"authored_attribute":"AbstractFaceOwnership","rows":[[0,0.0],[1,.75],[2,.25],[3,1.0]]}
    return raw,w,m,i,t
def run(raw,w,m,i,t):return derive_ownership(raw,w,m,i,t,sha(raw),sha(canonical(w)),sha(canonical(m)),sha(canonical(t)))
class Test(unittest.TestCase):
    def test_source_scalar_and_uv_split(self):
        raw,w,m,i,t=inputs();original=canonical(w)
        out,proof=run(raw,w,m,i,t)
        self.assertEqual(canonical(w),original);self.assertTrue(proof["original_bin_exact"]);self.assertTrue(proof["actual_raw_proof"]["Skin"]["ownership_scalar_exact"])
        self.assertEqual(proof["actual_raw_proof"]["Skin"]["ownership_source_vertices"],4)
        n=struct.unpack_from("<I",out,12)[0];d=json.loads(out[20:20+n]);b=out[28+n:]
        p=d["meshes"][0]["primitives"][0];a=d["accessors"][p["attributes"][ATTRIBUTE]];v=d["bufferViews"][a["bufferView"]]
        self.assertEqual(list(struct.iter_unpack("<f",b[v["byteOffset"]:v["byteOffset"]+v["byteLength"]])),[(0.,),(.75,),(.25,),(.75,),(1.,)])
        self.assertTrue(all(ATTRIBUTE not in q["primitives"][0]["attributes"] for q in d["meshes"][1:]))
        with self.assertRaises(ValueError):raw_check(out,w,i)
        with self.assertRaises(ValueError):raw_check(out,w,i,skin_atlas=True,skin_ownership=dict(t["rows"]))
        # Corrupt one UV seam copy but retain original table and all other bytes.
        changed=bytearray(b);struct.pack_into("<f",changed,v["byteOffset"]+3*4,.5)
        with self.assertRaises(ValueError):raw_check(encode(d,changed),w,i,skin_ownership=dict(t["rows"]))
        a["count"]-=1
        with self.assertRaises(ValueError):raw_check(encode(d,b),w,i,skin_ownership=dict(t["rows"]))
    def test_table_refusals(self):
        for change in (lambda t:t["rows"].pop(),lambda t:t["rows"].append([4,.5]),lambda t:t["rows"].__setitem__(1,[0,.5]),lambda t:t["rows"].__setitem__(1,[1,1.1]),lambda t:t["rows"].__setitem__(1,[1,.1]),lambda t:t["rows"].__setitem__(1,[1,True]),lambda t:t.update(mask_sha256="0"*64),lambda t:t.update(attribute="OTHER")):
            raw,w,m,i,t=inputs();change(t)
            with self.assertRaises(ValueError):run(raw,w,m,i,t)
        raw,w,m,i,t=inputs()
        with self.assertRaises(ValueError):derive_ownership(raw,w,m,i,t,sha(raw),sha(canonical(w)),sha(canonical(m)),"0"*64)
if __name__=="__main__":unittest.main()
