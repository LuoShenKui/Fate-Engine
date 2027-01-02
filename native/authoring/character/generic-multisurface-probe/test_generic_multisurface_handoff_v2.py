"""Pure explicit plan/actual-graph contract tests (not Blender/native evidence)."""
import copy,unittest
from generic_multisurface_handoff_v2 import SCHEMA,validate,semantic_tree

def fixture():
    return {"schema":SCHEMA,"rig":{"id":"rig","object":"ArtistRig"},
        "bones":[{"id":k,"bone":n} for k,n in (("body","Body"),("wing","Wing"),("tip","Tip"),("left","Eye.L"),("right","Eye.R"))],
        "surfaces":[{"id":"owner:"+r,"node_id":"node:"+r,"object":r+"Mesh","role":r,"material":r+"Mat","allowed_bones":a,"exclusive_bone":e}
                    for r,a,e in (("Skin",["body","wing"],None),("LeftEye",["left"],"left"),("RightEye",["right"],"right"),("Wing",["wing","tip"],None))],
        "semantic_groups":[{"id":"extension:wing","kind":"wing","root":"wing","bones":["wing","tip"]},{"id":"eye:left","kind":"eye","root":"left","bones":["left"]},{"id":"eye:right","kind":"eye","root":"right","bones":["right"]}]}
class Test(unittest.TestCase):
    def test_valid(self):
        p=fixture();self.assertEqual(validate(p),p)
        self.assertTrue(semantic_tree(p,{"body":None,"wing":"body","tip":"wing","left":"body","right":"body"}))
    def test_plan_rejections(self):
        changes=(
            lambda p:p.update(schema="fate.artist.generic-deform-rig.v1"),
            lambda p:p.update(surfaces=p["surfaces"][:1]),
            lambda p:p["surfaces"][1].update(id=p["surfaces"][0]["id"]),
            lambda p:p["surfaces"][1].update(node_id="body"),
            lambda p:p["surfaces"][1].update(role="Skin"),
            lambda p:p["surfaces"][1].update(material="SkinMat"),
            lambda p:p["surfaces"][0]["allowed_bones"].append("left"),
            lambda p:p["surfaces"][1].update(allowed_bones=["left","body"]),
            lambda p:p["bones"][1].update(id="body"),
            lambda p:p["semantic_groups"][1].update(bones=["left","wing"]),
            lambda p:p["surfaces"][0].update(texture="unknown"),
            lambda p:p.update(shape_targets=["Unsupported"]),
        )
        for i,change in enumerate(changes):
            with self.subTest(i=i):
                p=fixture()
                change(p)
                with self.assertRaises(ValueError):validate(p)
    def test_actual_graph_rejections(self):
        p=fixture()
        for parents in (
            {"body":None,"wing":"body","tip":"body","left":"body","right":"body"},
            {"body":None,"wing":"tip","tip":"wing","left":"body","right":"body"},
            {"body":None,"wing":"outside","tip":"wing","left":"body","right":"body"},
        ):
            with self.assertRaises(ValueError):semantic_tree(p,parents)
if __name__=="__main__":unittest.main()
