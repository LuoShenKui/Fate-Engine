"""Pure pair source-row comparison only; no DCC evidence is manufactured."""
import copy,unittest
from test_static_inspection_export import fixture
from static_inspection_sculpt_comparison import source_corner_proof

def pair():
    n,_,i=fixture();p=copy.deepcopy(n);p["evaluated_l2_sha256"]="c"*64
    for t in p["surfaces"][0]["triangles"]:
        for c in t["corners"]:
            if c["vertex"]==1:c["position"]=[.11,0,0]
    return n,p,i,dict(i)

class PairProof(unittest.TestCase):
    def test_positive_seam(self):
        n,p,i,j=pair();r=source_corner_proof(n,p,i,j)
        self.assertEqual(r,{"skin_source_triangles":2,"skin_oriented_corners":6,"changed_skin_source_vertices":1,
                           "exact_source_corner_ids_uv_order":True,"exact_eye_rows":True,"exact_pigment_bytes":True})
    def test_only_signed_zero_is_not_movement(self):
        n,p,i,j=pair()
        p["surfaces"][0]["triangles"]=copy.deepcopy(n["surfaces"][0]["triangles"])
        for t in p["surfaces"][0]["triangles"]:
            for c in t["corners"]:
                if c["vertex"]==0:c["position"]=[-0.0,0.0,0.0]
        with self.assertRaisesRegex(ValueError,"actual positive selected Skin float32 vertex change"):
            source_corner_proof(n,p,i,j)
    def test_refusals(self):
        for change in (
            lambda n,p,i,j:p.update(source_sha256="0"*64),
            lambda n,p,i,j:p.update(evaluated_l2_sha256=n["evaluated_l2_sha256"]),
            lambda n,p,i,j:p["surfaces"][0].update(mirrored=True),
            lambda n,p,i,j:p["surfaces"][0]["triangles"].reverse(),
            lambda n,p,i,j:p["surfaces"][0]["triangles"][0]["corners"].reverse(),
            lambda n,p,i,j:p["surfaces"][0]["triangles"][0]["corners"][1].update(uv=[.8,0]),
            lambda n,p,i,j:p["surfaces"][1]["triangles"][0]["corners"][0].update(position=[.1,0,0]),
            lambda n,p,i,j:j.update(LeftEye=j["RightEye"]),
            lambda n,p,i,j:p["surfaces"][0].update(triangles=copy.deepcopy(n["surfaces"][0]["triangles"])),
        ):
            with self.subTest(change=change):
                n,p,i,j=pair();change(n,p,i,j)
                with self.assertRaises(ValueError):source_corner_proof(n,p,i,j)
if __name__=="__main__":unittest.main()
