"""Pure actual raw GLB index-map and ambiguity tests; not Blender evidence."""
import copy,os,tempfile,unittest
from pathlib import Path
from generic_multisurface_handoff_v2 import canonical,read,private_dir
from generic_multisurface_export_map import export_map,match_owner_indices
from make_generic_multisurface_probe import make
from test_generic_multisurface_raw import witness
from verify_generic_multisurface_glb import verify,sha,corner
class Test(unittest.TestCase):
    def test_actual_raw_separate_shared(self):
        for shared in (False,True):
            w=witness(shared);wr=canonical(w);gb=make(shared)
            m={"schema":"fate.artist.generic-multisurface-source-map.v2","source_sha256":w["source_sha256"],"semantic_groups":[],
               "surfaces":[{"id":s["id"],"role":s["id"],"raw_vertex_count":3,"seam_vertex_source_ids":[0,1,2]} for s in w["surfaces"]]}
            mr=canonical(m);self.assertTrue(verify(gb,wr,sha(gb),sha(wr))["raw_source_witness_matched"])
            got=export_map(gb,wr,mr);self.assertEqual(got["glb_sha256"],sha(gb))
            for s,r in zip(w["surfaces"],got["surfaces"],strict=True):
                self.assertEqual(r,{"id":s["id"],"node_id":s["node"],"export_vertex_source_ids":[0,1,2],"export_vertex_witness_indices":[0,1,2]})
            bad=copy.deepcopy(m);bad["surfaces"][0]["seam_vertex_source_ids"]=[0,0,2]
            with self.assertRaises(ValueError):export_map(gb,wr,canonical(bad))
    def test_alias_rejected(self):
        # Two independently authored oriented triangles, the second has a
        # geometrically identical but distinct raw source vertex at A.
        def v(x,y):return {"position":[x,y,0],"normal":[0,0,1],"uv":[x,y],"weights":{"bone":1}}
        vv=[v(0,0),v(1,0),v(0,1),v(0,0),v(-1,0),v(0,-1)]
        surface={"vertices":vv,"triangles":[[0,1,2],[3,4,5]]}
        cc=[corner(v) for v in vv]
        raw,wi=match_owner_indices(surface,list(range(6)),cc,list(range(6)))
        self.assertEqual((raw,wi),(list(range(6)),list(range(6))))
        with self.assertRaisesRegex(ValueError,"ambiguously merged distinct raw source IDs"):
            match_owner_indices(surface,list(range(6)),[cc[k] for k in (0,1,2,4,5)],[0,1,2,0,3,4])
    def test_owner_file_guards(self):
        with tempfile.TemporaryDirectory() as tmp:
            p=Path(tmp);private_dir(p);f=p/"ordinary";f.write_bytes(b"exact");f.chmod(0o600)
            self.assertEqual(read(f,16),b"exact")
            f.chmod(0o622)
            with self.assertRaises(ValueError):read(f,16)
            f.chmod(0o600);other=p/"hardlink";os.link(f,other)
            with self.assertRaises(ValueError):read(f,16)
            other.unlink();other.symlink_to(f)
            with self.assertRaises(ValueError):read(other,16)
            self.assertEqual(read(f,16),b"exact")
if __name__=="__main__":unittest.main()
