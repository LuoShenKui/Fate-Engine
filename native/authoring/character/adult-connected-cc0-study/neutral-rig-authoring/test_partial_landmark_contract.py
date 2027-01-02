"""Abstract data only; no human landmark, no Blender."""
import copy,unittest
from partial_landmark_contract import SCHEMA,ROLES,validate
H="a"*64;W="b"*64;E="d"*64
M={"body":{"vertices":[(0.,0.,0.),(.1,0.,0.),(0.,.1,0.)],"triangles":{(0,1,2)}}}
def doc():
    return {"schema":SCHEMA,"source_sha256":H,"source_witness_sha256":W,"evaluated_neutral_sha256":E,"records":[{"role":"shoulder.L","position_m":[0,0,.01],
      "anchor":{"mesh":"body","triangle":[0,1,2],"barycentric":[1,0,0],"surface_m":[0,0,0]},"roll_axis_unit":[0,0,1],"operator_confirmed":True}],
      "missing_roles":[r for r in ROLES if r!="shoulder.L"],"stageable":False}
class Test(unittest.TestCase):
    def test_partial(self):self.assertEqual(set(validate(doc(),H,W,E,M)),{"shoulder.L"})
    def test_missing_or_stale(self):
        for change in (lambda d:d.update(source_sha256="c"*64),lambda d:d.update(evaluated_neutral_sha256="c"*64),lambda d:d.update(missing_roles=[]),lambda d:d.update(stageable=True),
                       lambda d:d["records"][0]["anchor"].update(triangle=[1,0,2]),lambda d:d["records"][0]["anchor"].update(surface_m=[0,0,.01]),
                       lambda d:d["records"][0].update(roll_axis_unit=[0,0,0]),lambda d:d["records"][0].update(operator_confirmed=False)):
            d=doc();change(d)
            with self.assertRaises(ValueError):validate(d,H,W,E,M)
    def test_outgoing_axis(self):
        d=doc();r=copy.deepcopy(d["records"][0]);r.update(role="elbow.L",position_m=[0,0,.02]);d["records"].append(r);d["missing_roles"].remove("elbow.L")
        with self.assertRaises(ValueError):validate(d,H,W,E,M)
if __name__=="__main__":unittest.main()
