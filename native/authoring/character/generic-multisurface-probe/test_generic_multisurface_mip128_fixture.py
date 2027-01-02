"""Pure deterministic pattern and synthetic byte-identity refusal tests."""
import copy,struct,unittest,zlib
from generic_multisurface_mip128_fixture import png128,compare_stock,LOW,HIGH,SIDE
from generic_multisurface_textured_v2 import rgb_png
from test_generic_multisurface_textured_v2 import textured
from test_generic_multisurface_raw import encode

def pixels(raw):
    p=8;chunks=[]
    while p<len(raw):
        n,k=struct.unpack_from(">I4s",raw,p);end=p+12+n;v=raw[p+8:p+8+n]
        assert zlib.crc32(k+v)&0xffffffff==struct.unpack_from(">I",raw,end-4)[0]
        chunks.append((k,v));p=end
    assert [k for k,_ in chunks]==[b"IHDR",b"IDAT",b"IEND"] and chunks[0][1]==struct.pack(">IIBBBBB",128,128,8,2,0,0,0)
    data=zlib.decompress(chunks[1][1]);assert len(data)==128*385
    out=[]
    for y in range(128):
        row=data[385*y:385*(y+1)];assert row[0]==0
        out.extend(tuple(row[x:x+3]) for x in range(1,385,3))
    return out

def repack_synthetic(d,b,change=None):
    # In-memory abstract test encoder only; actual stock is never repacked.
    q=copy.deepcopy(d);out=bytearray();im={row["bufferView"]:i for i,row in enumerate(d["images"])}
    for i,v in enumerate(q["bufferViews"]):
        x=d["bufferViews"][i];start=x.get("byteOffset",0);raw=bytes(b[start:start+x["byteLength"]])
        if i in im:raw=png128(im[i])
        elif change=="geometry" and i==0:raw=bytes((raw[0]^1,))+raw[1:]
        while len(out)%4:out.append(0)
        v["byteOffset"]=len(out);v["byteLength"]=len(raw);out.extend(raw)
    while len(out)%4:out.append(0)
    q["buffers"][0]["byteLength"]=len(out)
    if change=="sampler":q["samplers"][0]["magFilter"]=9728
    if change=="view":q["images"][0]["bufferView"]=q["images"][1]["bufferView"]
    return encode(q,out)

class Test(unittest.TestCase):
    def test_actual_pattern_bytes(self):
        self.assertEqual(SIDE,128);self.assertEqual(len({png128(i) for i in range(4)}),4)
        for i in range(4):
            raw=png128(i);self.assertEqual(rgb_png(raw),(128,128));self.assertEqual(raw,png128(i))
            p=pixels(raw);self.assertEqual(set(p),{LOW[i],HIGH[i]})
            blocks=[]
            for y in range(0,128,2):
                for x in range(0,128,2):
                    count=sum(p[(y+dy)*128+x+dx]==HIGH[i] for dy in (0,1) for dx in (0,1))
                    self.assertIn(count,(1,3));blocks.append(count)
            self.assertEqual(set(blocks),{1,3})
            self.assertNotEqual(p,[p[y*128+127-x] for y in range(128) for x in range(128)])
            self.assertNotEqual(p,[p[(127-y)*128+x] for y in range(128) for x in range(128)])
            self.assertNotEqual(p,[p[x*128+y] for y in range(128) for x in range(128)])
    def test_stock_identity_and_refusal(self):
        d,b,_,_,_=textured();old=encode(d,b);new=repack_synthetic(d,b)
        r=compare_stock(old,new);self.assertTrue(r["metadata_unchanged_except_image_packing"])
        self.assertEqual(len(r["image_views"]),3);self.assertTrue(r["non_image_views"])
        for change in ("geometry","sampler","view"):
            with self.assertRaises(ValueError):compare_stock(old,repack_synthetic(d,b,change))
        with self.assertRaises(ValueError):compare_stock(old,old)
if __name__=="__main__":unittest.main()
