#!/usr/bin/env python3
import copy
import json
from pathlib import Path
import tempfile
import unittest

from retime_swing_phase import canonical, derive_project, retime_clip, sha


class RetimeSwing(unittest.TestCase):
    def setUp(self):
        self.nodes=["upper","lower","foot"]
        self.support=[.55,.75,.02]
        self.anchors=[[.1,.1],[.2,.23],[.4,.4]]
        keys=[[i/10,0.,0.,0.,1.] for i in range(11)]
        self.clip={"version":1,"duration_seconds":1.,
                   "tracks":[{"node":n,"rotation_xyzw":copy.deepcopy(keys)} for n in self.nodes+["other"]]}

    def test_only_temporal_keys_of_selected_chain_change(self):
        source=copy.deepcopy(self.clip)
        derived,changes=retime_clip(self.clip,self.nodes,self.support,self.anchors)
        self.assertEqual(source,self.clip)
        self.assertEqual(set(changes),set(self.nodes))
        self.assertEqual(derived["tracks"][-1],source["tracks"][-1])
        for a,b in zip(source["tracks"][:3],derived["tracks"][:3]):
            self.assertEqual([k[1:] for k in a["rotation_xyzw"]],[k[1:] for k in b["rotation_xyzw"]])
            self.assertEqual(a["rotation_xyzw"][:2],b["rotation_xyzw"][:2])
            self.assertEqual(a["rotation_xyzw"][4:],b["rotation_xyzw"][4:])
            self.assertAlmostEqual(b["rotation_xyzw"][2][0],.23)

    def test_support_overlap_and_neighbour_overlap_rejected(self):
        for anchors,support in (([[.4,.4],[.6,.62],[.8,.8]],self.support),
                                ([[.4,.4],[.48,.49],[.52,.52]],[.53,.75,.02])):
            with self.assertRaisesRegex(ValueError,"support"):
                retime_clip(self.clip,self.nodes,support,anchors)

    def test_invalid_maps_and_missing_track_rejected(self):
        for anchors in ([[.1,.11],[.2,.23],[.4,.4]], [[.1,.1],[.2,.4],[.4,.4]],
                        [[.1,.1],[.2,float("nan")],[.4,.4]], [[.1,.1],[.2,.2],[.4,.4]], [[.1,.1],[.2,10**500],[.4,.4]], [[.1,.1],[.2,True],[.4,.4]]):
            with self.assertRaises(ValueError):
                retime_clip(self.clip,self.nodes,self.support,anchors)
        with self.assertRaisesRegex(ValueError,"Missing or duplicate"):
            retime_clip(self.clip,["upper","lower","absent"],self.support,self.anchors)
        invalid=copy.deepcopy(self.clip)
        invalid["tracks"][0]["translation_xyz"]=[]
        with self.assertRaisesRegex(ValueError,"unsupported channels"):
            retime_clip(invalid,self.nodes,self.support,self.anchors)

    def test_signed_project_derivation_is_reversible_and_refuses_clobber(self):
        with tempfile.TemporaryDirectory() as folder:
            root=Path(folder); motion=root/"move.json"; source=root/"source.project.json"; output=root/"new.project.json"
            motion.write_bytes(canonical(self.clip))
            doc={"character":{"locomotion":{"move":{"path":motion.name,"sha256":sha(motion.read_bytes())},
                      "walk_support":{"left":{"nodes":self.nodes,"phase":self.support}}}},"recipe":"unchanged.json"}
            source.write_bytes(canonical(doc))
            original=source.read_bytes();payload=motion.read_bytes()
            r=derive_project(source,output,"left",self.anchors)
            new_doc=json.loads(output.read_text());derived=root/new_doc["character"]["locomotion"]["move"]["path"]
            self.assertEqual(sha(derived.read_bytes()),r["derived_sha256"])
            self.assertEqual(new_doc["recipe"],doc["recipe"])
            self.assertEqual(source.read_bytes(),original);self.assertEqual(motion.read_bytes(),payload)
            self.assertEqual(derive_project(source,output,"left",self.anchors),r)
            output.write_text("another descriptor")
            with self.assertRaisesRegex(ValueError,"overwrite"):
                derive_project(source,output,"left",self.anchors)
            motion.write_bytes(b"wrong")
            with self.assertRaisesRegex(ValueError,"fingerprint"):
                derive_project(source,root/"other.project.json","left",self.anchors)
            self.assertFalse((root/"other.project.json").exists())


if __name__=="__main__":
    unittest.main()
