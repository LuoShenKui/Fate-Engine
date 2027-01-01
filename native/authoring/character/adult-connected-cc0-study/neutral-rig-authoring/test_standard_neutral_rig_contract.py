"""Pure abstract metadata tests; no human position, Blender, or asset input."""
import copy
from pathlib import Path
import sys
import tempfile
import unittest

sys.path.insert(0,str(Path(__file__).resolve().parent))
from standard_neutral_rig_contract import anchor_point, landmarks, bone_graph, validate_weights, read_json, PARENTS

class SourceContract(unittest.TestCase):
    def setUp(self):
        # Abstract triangle only, not anatomy or production landmark data.
        self.meshes={"body":{"vertices":[(0.,0.,0.),(.1,0.,0.),(0.,.1,0.)],"triangles":{(0,1,2)}}}
        self.anchor={"mesh":"body","triangle":[0,1,2],"barycentric":[.5,.25,.25],"surface_m":[.025,.025,0.]}
        self.marks=[{"id":"a","position_m":[.025,.025,.01],"anchors":[self.anchor]},
                    {"id":"b","position_m":[.025,.025,.02],"anchors":[self.anchor]}]
    def test_actual_triangle_and_required_mark(self):
        d,p=anchor_point(self.anchor,self.meshes)
        self.assertEqual(d,"body");self.assertEqual(p,(.025,.025,0.))
        self.assertEqual(set(landmarks(self.marks,self.meshes)),{"a","b"})
    def test_wrong_triangle_and_drift(self):
        for key,value in (("triangle",[0,2,1]),("barycentric",[.7,.5,.2]),("surface_m",[.026,.025,0.]),("mesh","unknown")):
            a=copy.deepcopy(self.anchor);a[key]=value
            with self.subTest(key=key),self.assertRaises(ValueError):anchor_point(a,self.meshes)
    def test_unanchored_and_far_and_duplicate(self):
        for rows in ([self.marks[0],self.marks[0]], [dict(self.marks[0],anchors=[]),self.marks[1]],
                     [dict(self.marks[0],position_m=[1.,1.,1.]),self.marks[1]]):
            with self.assertRaises(ValueError):landmarks(rows,self.meshes)
    def test_missing_role_and_malformed_axis(self):
        with self.assertRaisesRegex(ValueError,"Complete standard human"):
            bone_graph([],landmarks(self.marks,self.meshes),self.meshes)
        # Deliberately incomplete synthetic rows: first malformed bone must
        # refuse before any attempt to make a complete human fixture.
        row={"id":"a","role":"root","parent":None,"head":"a","tail":"b","roll_axis_unit":[0.,0.,1.],"deform":False}
        with self.assertRaisesRegex(ValueError,"Roll axis"):
            bone_graph([row]*len(PARENTS),landmarks(self.marks,self.meshes),self.meshes)
    def test_strict_json(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d)/"doc.json"
            for raw in ('{"a":1,"a":2}','{"a":NaN}'):
                p.write_text(raw)
                with self.assertRaises(ValueError):read_json(p,128)
            p.write_text('{"a":1}')
            self.assertEqual(read_json(p,128)[0],{"a":1})
            with self.assertRaises(ValueError):read_json(p,1)

class WeightContract(unittest.TestCase):
    def setUp(self):
        # Abstract adjacent deformation roles only, not a fitted body.
        self.bones=[{"id":"root","role":"root","parent":None,"deform":False},
                    {"id":"a","role":"abstract_a","parent":"root","deform":True},
                    {"id":"b","role":"abstract_b","parent":"a","deform":True},
                    {"id":"e","role":"eye.L","parent":"b","deform":True}]
        self.edges=[(0,1),(1,2),(2,3)]
        self.doc={"schema":"fate.artist.standard-neutral-body-weights.v1","plan_sha256":"p","source_witness_sha256":"s",
                  "regions":[{"id":"r","permitted_bones":["a","b"]}],
                  "vertices":[{"vertex":i,"region":"r","influences":[{"bone":"a","weight":.5},{"bone":"b","weight":.5}]} for i in range(4)]}
    def check(self,doc):
        return validate_weights(doc,"p","s",self.bones,4,self.edges)
    def test_positive(self):
        self.assertEqual(self.check(self.doc),{i:{"a":.5,"b":.5} for i in range(4)})
    def test_invalid_rows_never_truncated_or_guessed(self):
        for influence in ([{"bone":"a","weight":.3},{"bone":"b","weight":.5}],
                          [{"bone":"e","weight":1.}],[{"bone":"root","weight":1.}],
                          [{"bone":"a","weight":.5},{"bone":"a","weight":.5}],
                          [{"bone":"a","weight":.2}]*5,[],[{"bone":"a","weight":True}]):
            trial=copy.deepcopy(self.doc);trial["vertices"][0]["influences"]=influence
            with self.subTest(influence=influence),self.assertRaises(ValueError):self.check(trial)
    def test_region_connectivity(self):
        trial=copy.deepcopy(self.doc);trial["regions"].append({"id":"q","permitted_bones":["a","b"]})
        trial["vertices"][1]["region"]="q";trial["vertices"][3]["region"]="q"
        with self.assertRaisesRegex(ValueError,"disconnected"):self.check(trial)
    def test_missing_vertex_and_stale_plan(self):
        trial=copy.deepcopy(self.doc);trial["vertices"].pop()
        with self.assertRaises(ValueError):self.check(trial)
        trial=copy.deepcopy(self.doc);trial["plan_sha256"]="stale"
        with self.assertRaises(ValueError):self.check(trial)

if __name__=="__main__":unittest.main()
