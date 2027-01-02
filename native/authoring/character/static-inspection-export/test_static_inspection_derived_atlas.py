import copy,json,struct,zlib,unittest
from test_static_inspection_export import fixture
from static_inspection_export import export,sha
from static_inspection_request import canonical
from static_inspection_derived_atlas import derive_control
def original_flat(color):
    def chunk(k,b):return struct.pack(">I",len(b))+k+b+struct.pack(">I",zlib.crc32(k+b)&0xffffffff)
    return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",4,4,8,6,0,0,0))+chunk(b"sRGB",b"\0")+chunk(b"IDAT",zlib.compress((b"\0"+bytes(color)*4)*4))+chunk(b"IEND",b"")
def inputs():
    w,m,i=fixture();w=json.loads(canonical(w));i["Skin"]=original_flat((21,32,43,255));w["surfaces"][0]["image_sha256"]=sha(i["Skin"])
    for t in w["surfaces"][0]["triangles"]:
        for c in t["corners"]:
            u,v=c["uv"];c["uv"]=[1.2+u*.5,2.2+v*.5]
    raw,_=export(w,m,i)
    return raw,w,m,i
def run(raw,w,m,i):return derive_control(raw,w,m,i,sha(raw),sha(canonical(w)),sha(canonical(m)))
class Test(unittest.TestCase):
    def test_constant_control_and_exact_other_streams(self):
        raw,w,m,i=inputs();before=canonical(w)
        out,r=run(raw,w,m,i)
        self.assertNotEqual(raw,out);self.assertEqual(canonical(w),before)
        self.assertTrue(r["other_payload_bytes_exact"] and r["all_control_pixels_original"])
        self.assertEqual(r["tile_count"],1);self.assertFalse(r["painted"] or r["stageable"] or r["native_verified"])
    def test_refusals(self):
        raw,w,m,i=inputs()
        with self.assertRaises(ValueError):derive_control(raw,w,m,i,"0"*64,sha(canonical(w)),sha(canonical(m)))
        w["surfaces"][0]["triangles"][0]["corners"][0]["uv"]=[.2,2.2]
        altered,_=export(w,m,i)
        with self.assertRaises(ValueError):run(altered,w,m,i)
        raw,w,m,i=inputs();i["Skin"]=original_flat((21,32,43,128));w["surfaces"][0]["image_sha256"]=sha(i["Skin"]);altered,_=export(w,m,i)
        with self.assertRaises(ValueError):run(altered,w,m,i)
if __name__=="__main__":unittest.main()
