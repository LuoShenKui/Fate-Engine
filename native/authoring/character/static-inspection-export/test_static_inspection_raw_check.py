"""Abstract raw decoder controls; no actual Blender/native source."""
import copy,json,struct,unittest
from static_inspection_export import export,encode,sha
from static_inspection_raw_check import raw_check,raw_check_pinned
from test_static_inspection_export import fixture,png

def parts(raw):
    jlen=struct.unpack_from("<I",raw,12)[0]
    return json.loads(raw[20:20+jlen]),bytearray(raw[28+jlen:])
def change_stream(raw,attribute,value):
    d,b=parts(raw);p=d["meshes"][0]["primitives"][0]
    accessor=p["indices"] if attribute=="indices" else p["attributes"][attribute]
    view=d["bufferViews"][d["accessors"][accessor]["bufferView"]]
    struct.pack_into("<I" if attribute=="indices" else "<f",b,view["byteOffset"],value)
    return encode(d,b)
class Test(unittest.TestCase):
    def test_actual_raw_oriented_corners(self):
        w,m,i=fixture();raw,_=export(w,m,i)
        p=raw_check_pinned(raw,w,i,sha(raw))
        self.assertEqual([p[r]["actual_oriented_corners"] for r in ("Skin","LeftEye","RightEye")],[6,3,3])
        self.assertEqual([p[r]["actual_unique_vertices"] for r in ("Skin","LeftEye","RightEye")],[5,3,3])
        self.assertTrue(all(v["indices_exact"] and v["position_normal_uv_exact"] and v["packed_png_exact"] for v in p.values()))
    def test_raw_hash_and_malformed(self):
        w,m,i=fixture();raw,_=export(w,m,i)
        with self.assertRaises(ValueError):raw_check_pinned(raw,w,i,"0"*64)
        with self.assertRaises(ValueError):raw_check_pinned(raw[:20],w,i,sha(raw[:20]))
        bad=bytearray(raw);bad[0]^=1;bad=bytes(bad)
        with self.assertRaises(ValueError):raw_check_pinned(bad,w,i,sha(bad))
        d,b=parts(raw);d["nodes"][0]["mesh"]=1;bad=encode(d,b)
        with self.assertRaises(ValueError):raw_check_pinned(bad,w,i,sha(bad))
    def test_independent_attribute_and_color_refusals(self):
        w,m,i=fixture();raw,_=export(w,m,i)
        for attr,value in (("indices",1),("indices",999),("POSITION",0.02),("NORMAL",0.3),("TEXCOORD_0",0.5)):
            bad=change_stream(raw,attr,value)
            with self.subTest(attr=attr,value=value),self.assertRaises(ValueError):raw_check_pinned(bad,w,i,sha(bad))
        changed=copy.deepcopy(i);changed["Skin"]=png((11,21,31))
        with self.assertRaises(ValueError):raw_check(raw,w,changed)
        # A syntactically valid newly encoded source color is not the retained expected PNG.
        other=copy.deepcopy(w);other["surfaces"][0]["image_sha256"]=sha(changed["Skin"])
        bad,_=export(other,m,changed)
        with self.assertRaises(ValueError):raw_check_pinned(bad,w,i,sha(bad))
if __name__=="__main__":unittest.main()
