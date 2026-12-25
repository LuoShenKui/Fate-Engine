import copy
import json
from pathlib import Path
import tempfile
import unittest

from PIL import Image
from author_face_painted_shadow import pack, sha, encode


class FacePaintedShadowAuthoring(unittest.TestCase):
    def setUp(self):
        self.tmp=tempfile.TemporaryDirectory();self.root=Path(self.tmp.name)
        self.atlas=self.root/"face.png";self.mask=self.root/"mask.png"
        x=Image.new("RGBA",(8,8),(43,71,99,255));x.putpixel((2,3),(7,17,5,128));x.save(self.atlas)
        mask=Image.new("L",(8,8),0);mask.putpixel((2,3),175);mask.save(self.mask)
        self.mat={"version":1,"materials":{"face":{"region":"Face","semantic":"Skin","face_field":{"png":"face.png","sha256":sha(self.atlas.read_bytes()),"head":"head","softness":.05}},"hair":{"semantic":"Hair"}}}
        self.profile=self.root/"mat.json";self.profile.write_bytes(encode(self.mat))
        self.project=self.root/"source.project.json";self.project.write_bytes(encode({"character":{"material_profile":{"path":self.profile.name,"sha256":sha(self.profile.read_bytes())}},"recipe":"original"}))
        self.output=self.root/"candidate.project.json"
    def tearDown(self):self.tmp.cleanup()
    def test_exact_channels_immutable_source_and_repeat(self):
        old={x:x.read_bytes() for x in (self.atlas,self.mask,self.profile,self.project)}
        r=pack(self.project,self.mask,self.output,"face",.18,[.55,.08,0.])
        cfg=json.loads(self.output.read_text());profile=self.root/cfg["character"]["material_profile"]["path"];assert sha(profile.read_bytes())==r["signed_material_sha256"]
        doc=json.loads(profile.read_text());f=doc["materials"]["face"]["face_field"];a=Image.open(self.atlas).convert("RGBA");b=Image.open(self.root/f["png"]).convert("RGBA")
        self.assertEqual([a.getchannel(k).tobytes() for k in "RGA"],[b.getchannel(k).tobytes() for k in "RGA"])
        self.assertEqual(b.getchannel("B").tobytes(),Image.open(self.mask).tobytes())
        self.assertEqual(doc["materials"]["hair"],self.mat["materials"]["hair"])
        self.assertEqual(f["head"],"head");self.assertEqual(f["softness"],.05);self.assertEqual(cfg["recipe"],"original")
        self.assertEqual(pack(self.project,self.mask,self.output,"face",.18,[.55,.08,0.]),r)
        self.assertEqual({x:x.read_bytes() for x in old},old)
    def test_invalid_source_style_and_mask_rejected(self):
        bad=self.root/"wrong.png";Image.new("L",(4,4),1).save(bad)
        for mask,slot,strength,tint in ((bad,"face",.2,[.2,.3,.4]),(self.mask,"hair",.2,[.2,.3,.4]),
                (self.mask,"face",float("nan"),[.2,.3,.4]),(self.mask,"face",1.1,[.2,.3,.4]),
                (self.mask,"face",.2,[.2,-.1,.4])):
            with self.assertRaises(ValueError):pack(self.project,mask,self.output,slot,strength,tint)
            self.assertFalse(self.output.exists())
        self.atlas.write_bytes(b"invalid")
        with self.assertRaisesRegex(ValueError,"fingerprint"):pack(self.project,self.mask,self.output,"face",.2,[.2,.3,.4])
        self.assertFalse(self.output.exists())
    def test_output_conflict_or_wrong_directory_refused(self):
        self.output.write_text("unrelated")
        with self.assertRaisesRegex(ValueError,"overwrite"):pack(self.project,self.mask,self.output,"face",.2,[.2,.3,.4])
        self.assertEqual(self.output.read_text(),"unrelated")
        with self.assertRaisesRegex(ValueError,"distinct"):pack(self.project,self.mask,self.project,"face",.2,[.2,.3,.4])

if __name__=="__main__":unittest.main()
