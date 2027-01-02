"""Pure schema tests; no real shape witness or native admission claimed."""
import copy,unittest
from static_inspection_sculpt_request import SCHEMA,validate
from static_inspection_request import ROLES
def fixture():
    rows=[{"role":r,"object":r+"obj","material":r+"mat","raw_sha256":"a"*64,"evaluated_sha256":"b"*64,"png_sha256":str(i+1)*64,"raw_face_count":12} for i,r in enumerate(ROLES)]
    posed=copy.deepcopy(rows);posed[0]["evaluated_sha256"]="c"*64
    return {"schema":SCHEMA,"source_sha256":"d"*64,"neutral_roles":rows,"posed_roles":posed,"skin_raw_faces":[0,1,2],"editable_raw_faces":[1],"relative_key":{"name":"AbstractPose","weight":.25,"coordinates_sha256":"e"*64}}
class SculptRequest(unittest.TestCase):
    def test_explicit(self):self.assertEqual(validate(fixture()),fixture())
    def test_refusals(self):
        for f in (
            lambda r:r.update(schema="fate.static-inspection.local-request.v1"),
            lambda r:r.update(editable_raw_faces=[]),lambda r:r.update(editable_raw_faces=[1,1]),
            lambda r:r.update(editable_raw_faces=[5]),lambda r:r["relative_key"].update(weight=0),
            lambda r:r["relative_key"].update(weight=True),lambda r:r["relative_key"].update(weight=.1),
            lambda r:r["relative_key"].update(name="Basis"),lambda r:r["relative_key"].update(coordinates_sha256="no"),
            lambda r:r["posed_roles"][1].update(evaluated_sha256="c"*64),
            lambda r:r["posed_roles"][0].update(raw_sha256="f"*64),
            lambda r:r["posed_roles"][0].update(evaluated_sha256="b"*64),
            lambda r:r["posed_roles"][2].update(png_sha256="f"*64),
        ):
            with self.subTest(f=f):
                r=fixture();f(r)
                with self.assertRaises(ValueError):validate(r)
if __name__=="__main__":unittest.main()
