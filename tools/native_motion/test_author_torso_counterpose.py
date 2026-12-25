#!/usr/bin/env python3
"""Offline authoring contract tests; requires the optional NumPy/SciPy tool env."""
import hashlib,json,struct,tempfile,unittest
from pathlib import Path
from author_torso_counterpose import author
def digest(b):return hashlib.sha256(b).hexdigest()
def write(p,o):p.write_text(json.dumps(o,indent=2)+'\n');return p.read_bytes()
class TorsoAuthorTest(unittest.TestCase):
    def fixture(self,root,nodes=None):
        names=['J_Bip_C_Spine','J_Bip_C_Chest','J_Bip_C_Head']
        if nodes is None:nodes=[{'name':n,'children':[i+1]} if i<2 else {'name':n} for i,n in enumerate(names)]+[{'name':'Leg'}]
        js=json.dumps({'nodes':nodes},separators=(',',':')).encode();js+=b' '*((-len(js))%4)
        glb=struct.pack('<4sIIII',b'glTF',2,20+len(js),len(js),0x4e4f534a)+js
        (root/'mesh.glb').write_bytes(glb)
        write(root/'manifest.json',{'runtime':{'entry':'mesh.glb','sha256':digest(glb)},'license':{'id':'CC0-1.0'}})
        keys=[[0,0,0,0,1],[1,0,0,0,1]]
        raw=write(root/'move.json',{'version':1,'duration_seconds':1.,'tracks':[{'node':n,'rotation_xyzw':keys} for n in names+['Leg']]})
        src=root/'original.project.json'
        write(src,{'character':{'asset_manifest':'manifest.json','locomotion':{'move':{'path':'move.json','sha256':digest(raw)},'walk_support':{'right':{'phase':[.08,.26,.015]},'left':{'phase':[.515,.686,.015]}}}}})
        return src
    def test_exact_non_target_and_no_overwrite(self):
        with tempfile.TemporaryDirectory() as d:
            p=Path(d);src=self.fixture(p);original=src.read_bytes();out=p/'candidate.project.json'
            result=author(src,out,2.)
            self.assertEqual(src.read_bytes(),original)
            project=json.loads(out.read_bytes());motion=p/project['character']['locomotion']['move']['path']
            raw=motion.read_bytes();self.assertEqual(digest(raw),result['derived_move_sha'])
            self.assertEqual(json.loads(raw)['tracks'][-1],json.loads((p/'move.json').read_bytes())['tracks'][-1])
            self.assertLess(result['max_head_world_orientation_error_at_keys_degrees'],1e-8)
            self.assertGreater(result['max_local_deviation_degrees']['J_Bip_C_Spine'],1.9)
            with self.assertRaises(ValueError):author(src,out,2.)
            self.assertEqual(motion.read_bytes(),raw)
    def test_reject_bad_contract(self):
        for mode in ('bad-signature','bad-stance','unlicensed','duplicate-name','cycle'):
            with self.subTest(mode=mode),tempfile.TemporaryDirectory() as d:
                p=Path(d);nodes=None
                if mode=='duplicate-name':nodes=[{'name':'J_Bip_C_Spine'},{'name':'J_Bip_C_Spine'}]
                if mode=='cycle':nodes=[{'name':'J_Bip_C_Spine','children':[1]},{'name':'J_Bip_C_Chest','children':[0]}]
                src=self.fixture(p,nodes);out=p/'candidate.project.json'
                if mode=='bad-signature':(p/'move.json').write_bytes(b'bad')
                if mode=='bad-stance':
                    obj=json.loads(src.read_text());obj['character']['locomotion']['walk_support']['left']['phase']=[.2,.6,.015];write(src,obj)
                if mode=='unlicensed':
                    obj=json.loads((p/'manifest.json').read_text());obj['license']['id']='unknown';write(p/'manifest.json',obj)
                with self.assertRaises(ValueError):author(src,out,2.)
                self.assertFalse(out.exists());self.assertEqual(list(p.glob('candidate*')),[])
if __name__=='__main__':unittest.main()
