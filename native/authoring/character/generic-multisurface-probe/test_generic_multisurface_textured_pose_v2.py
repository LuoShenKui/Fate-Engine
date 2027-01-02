"""Pure explicit selection tests, not Blender or animation evidence."""
import copy,unittest
from generic_multisurface_textured_pose_v2 import SCHEMA,LINEAGE,validate,match_lineage
from generic_multisurface_textured_v2 import SCHEMA as PLAN
from test_generic_multisurface_pose_v2 import spec as neutral_spec
from test_generic_multisurface_handoff_v2 import fixture

def pair():
    p=fixture();p["schema"]=PLAN
    for s in p["surfaces"]:s["image"]=s["role"]+"Pigment"
    sp=neutral_spec();sp["schema"]=SCHEMA
    for i,k in enumerate(LINEAGE):sp[k]=str(i+1)*64
    return p,sp
class Test(unittest.TestCase):
    def test_exact_nine(self):
        p,s=pair();self.assertEqual(validate(s,p),s)
        pins={k:s[k] for k in LINEAGE};self.assertEqual(match_lineage(s,pins),pins)
        for k in LINEAGE:
            q=dict(pins);q[k]="f"*64
            with self.assertRaises(ValueError):match_lineage(s,q)
            q=copy.deepcopy(s);del q[k]
            with self.assertRaises(ValueError):validate(q,p)
    def test_no_neutral_or_control_bypass(self):
        p,s=pair()
        with self.assertRaises(ValueError):validate(neutral_spec(),p)
        with self.assertRaises(ValueError):validate(s,fixture())
        for f in (lambda q:q["rotations"][0].update(degrees=91),lambda q:q["rotations"][0].update(bone_id="unknown"),lambda q:q.update(required_moving_owners=["unknown"]),lambda q:q.update(require_mixed_positive=1)):
            q=copy.deepcopy(s);f(q)
            with self.assertRaises(ValueError):validate(q,p)
if __name__=="__main__":unittest.main()
