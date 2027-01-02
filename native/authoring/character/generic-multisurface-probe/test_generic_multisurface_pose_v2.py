"""Pure pose declaration and actual stable graph policy tests; no pose evidence."""
import unittest
from generic_multisurface_pose_v2 import SCHEMA,validate,affected_nodes
from test_generic_multisurface_handoff_v2 import fixture

def spec():
    return {"schema":SCHEMA,"source_sha256":"1"*64,"plan_sha256":"2"*64,"stage_receipt_sha256":"3"*64,"cold_receipt_sha256":"4"*64,
            "rotations":[{"bone_id":"wing","local_axis":[0,0,1],"degrees":30},{"bone_id":"left","local_axis":[0,0,1],"degrees":-45}],
            "required_moving_owners":["owner:Skin","owner:Wing","owner:LeftEye"],"require_mixed_positive":True}
class Test(unittest.TestCase):
    def test_positive(self):
        p=fixture();s=spec();self.assertEqual(validate(s,p),s)
        nodes=[{"id":k,"parent":v} for k,v in (("rig",None),("body","rig"),("wing","body"),("tip","wing"),("left","body"),("right","body"),("node:Skin",None))]
        self.assertEqual(affected_nodes(nodes,s["rotations"]),{"wing","tip","left"})
    def test_spec_negatives(self):
        for f in (
            lambda s:s.update(schema="bad"),lambda s:s.update(source_sha256="bad"),
            lambda s:s["rotations"][0].update(bone_id="unknown"),lambda s:s["rotations"][1].update(bone_id="wing"),
            lambda s:s["rotations"][0].update(local_axis=[0,0,0]),lambda s:s["rotations"][0].update(local_axis=[0,0,2]),
            lambda s:s["rotations"][0].update(degrees=0),lambda s:s["rotations"][0].update(degrees=91),
            lambda s:s.update(required_moving_owners=["unknown"]),lambda s:s.update(required_moving_owners=["owner:Skin","owner:Skin"]),
            lambda s:s.update(require_mixed_positive=1),
        ):
            with self.subTest(f=f):
                s=spec();f(s)
                with self.assertRaises(ValueError):validate(s,fixture())
    def test_bad_actual_graph(self):
        with self.assertRaises(ValueError):affected_nodes([{"id":"wing","parent":"tip"},{"id":"tip","parent":"wing"},{"id":"left","parent":None}],spec()["rotations"])
if __name__=="__main__":unittest.main()
