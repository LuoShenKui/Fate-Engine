#!/usr/bin/env python3
import copy,json,tempfile,unittest
from pathlib import Path
from author_flight_arc import author,derive_curve
from retime_swing_phase import sha,canonical

class FlightArcTest(unittest.TestCase):
    def setUp(self):
        self.curve=[[0,0],[.05,0],[.08,-.025],[.26,-.02],[.28,0],[.47,0],[.515,-.03],[.686,-.02],[.73,0],[1,0]]
        self.supports=[[.515,.686,.015],[.08,.26,.015]]
        self.intervals=[[.28,.47,2],[.73,1,3]]
    def test_exact_source_and_protection(self):
        with tempfile.TemporaryDirectory() as td:
            p=Path(td);move=p/"original.motion.json";move.write_bytes(b'{}')
            src=p/"original.project.json";out=p/"candidate.project.json"
            doc={"other":{"value":"unchanged"},"character":{"locomotion":{"move":{"path":move.name,"sha256":sha(move.read_bytes())},"move_visual_root_y_curve":self.curve,"walk_support":{"left":{"phase":self.supports[0]},"right":{"phase":self.supports[1]}}}}}
            raw=canonical(doc);src.write_bytes(raw)
            result=author(src,out,self.intervals,.015)
            new=json.loads(out.read_bytes())
            self.assertEqual(result["new_keys"],5);self.assertEqual(src.read_bytes(),raw)
            for k in self.curve:self.assertIn(k,new["character"]["locomotion"]["move_visual_root_y_curve"])
            new["character"]["locomotion"]["move_visual_root_y_curve"]=self.curve
            self.assertEqual(new,doc)
            with self.assertRaises(ValueError):author(src,out,self.intervals,.015)
            move.write_bytes(b'bad');invalid=p/"bad.project.json"
            with self.assertRaises(ValueError):author(src,invalid,self.intervals,.015)
            self.assertFalse(invalid.exists())
    def test_reject_bad_inputs(self):
        for intervals,amp in [([[.05,.26,2]],.015),([[.28,.47,2]],float('nan')),([[.28,.47,2]],.026),([[.28,.47,2],[.28,.47,3]],.015),([[.28,.4,2]],.015),([[.28,.47,4]],.015)]:
            with self.subTest(intervals=intervals,amp=amp):
                with self.assertRaises(ValueError):derive_curve(self.curve,self.supports,intervals,amp)
        with self.assertRaises(ValueError):derive_curve(self.curve,[],self.intervals,.015)
        bad=copy.deepcopy(self.curve);bad.insert(1,[0,0])
        with self.assertRaises(ValueError):derive_curve(bad,self.supports,self.intervals,.015)
        filled=sorted(self.curve+[[i/10000,-.01] for i in range(1,23)])
        with self.assertRaises(ValueError):derive_curve(filled,self.supports,self.intervals,.015)
if __name__=='__main__':unittest.main()
