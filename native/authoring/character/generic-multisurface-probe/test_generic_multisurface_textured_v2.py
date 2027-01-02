"""Pure authored abstract pigment/stock raw tests, not Blender evidence."""
import copy,struct,unittest,zlib
from generic_multisurface_handoff_v2 import canonical
from generic_multisurface_textured_v2 import SCHEMA,validate_plan,rgb_png,pigment_witness,verify_textured
from test_generic_multisurface_handoff_v2 import fixture
from test_generic_multisurface_raw import witness,decode,encode
from make_generic_multisurface_probe import make
from verify_generic_multisurface_glb import verify,sha
def png(seed):
    def chunk(k,b):return struct.pack(">I",len(b))+k+b+struct.pack(">I",zlib.crc32(k+b)&0xffffffff)
    rows=[b"\0"+b"".join(bytes((seed+x*7,y*11,seed+y*5)) for x in range(4)) for y in range(4)]
    return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",4,4,8,2,0,0,0))+chunk(b"IDAT",zlib.compress(b"".join(rows)))+chunk(b"IEND",b"")
def textured():
    w=witness(True);wr=canonical(w);d,b=decode(make(True));images={};rows=[]
    d["images"]=[];d["textures"]=[];d["samplers"]=[{"magFilter":9729,"minFilter":9987}]
    for i,s in enumerate(w["surfaces"]):
        raw=png(30+i*30);images[s["id"]]=raw;name="Pigment"+str(i)
        while len(b)%4:b.append(0)
        v=len(d["bufferViews"]);d["bufferViews"].append({"buffer":0,"byteOffset":len(b),"byteLength":len(raw)});b.extend(raw)
        d["images"].append({"name":name,"mimeType":"image/png","bufferView":v});d["textures"].append({"source":i,"sampler":0})
        d["materials"][i]["pbrMetallicRoughness"]={"baseColorTexture":{"index":i},"metallicFactor":0,"roughnessFactor":.5}
        rows.append({"id":s["id"],"material":s["material"]["name"],"image":name,"png_sha256":sha(raw),"size_bytes":len(raw),"width":4,"height":4,"uv_set":0,"projection":"FLAT","wrap":"REPEAT","interpolation":"Linear","double_sided":False})
    while len(b)%4:b.append(0)
    d["buffers"][0]["byteLength"]=len(b);pr=canonical(pigment_witness(w["source_sha256"],"a"*64,wr,rows))
    return d,b,wr,pr,images
class Test(unittest.TestCase):
    def test_plan(self):
        p=fixture();p["schema"]=SCHEMA
        for s in p["surfaces"]:s["image"]=s["role"]+"Pigment"
        self.assertEqual(validate_plan(p),p)
        for f in (lambda q:q["surfaces"][1].update(image=q["surfaces"][0]["image"]),lambda q:q["surfaces"][0].pop("image"),lambda q:q.update(schema="fate.artist.generic-deform-rig.v2")):
            q=copy.deepcopy(p);f(q)
            with self.assertRaises(ValueError):validate_plan(q)
    def test_positive_and_old_refusal(self):
        d,b,wr,pr,ims=textured();g=encode(d,b);r=verify_textured(g,wr,pr,ims,"a"*64)
        self.assertEqual(len(r["actual_texture_owners"]),3);self.assertEqual(r["geometry"]["corner_matches"],9)
        with self.assertRaises(ValueError):verify(g,wr,sha(g),sha(wr))
    def test_raw_negatives(self):
        for f in (
            lambda d,b,im:d["images"][0].update(uri="foreign.png"),
            lambda d,b,im:d["images"][0].update(name="foreign"),
            lambda d,b,im:d["textures"][1].update(source=0),
            lambda d,b,im:d["samplers"][0].update(magFilter=9728),
            lambda d,b,im:d["samplers"][0].update(wrapS=33071),
            lambda d,b,im:d["materials"][0].update(alphaMode="BLEND"),
            lambda d,b,im:d["materials"][0]["pbrMetallicRoughness"]["baseColorTexture"].update(texCoord=1),
            lambda d,b,im:d["materials"][0]["pbrMetallicRoughness"].update(normalTexture={"index":0}),
            lambda d,b,im:d["images"][0].update(bufferView=d["accessors"][0]["bufferView"]),
            lambda d,b,im:im.update({"body-surface":png(77)}),
        ):
            d,b,wr,pr,im=textured();f(d,b,im)
            with self.assertRaises(ValueError):verify_textured(encode(d,b),wr,pr,im,"a"*64)
    def test_dimension_type(self):
        d,b,wr,pr,im=textured()
        import json
        p=json.loads(pr);p["surfaces"][0]["width"]=4.0
        with self.assertRaisesRegex(ValueError,"exact distinct measured original pigment bytes/dimensions"):
            verify_textured(encode(d,b),wr,canonical(p),im,"a"*64)
    def test_png(self):
        raw=png(12);self.assertEqual(rgb_png(raw),(4,4))
        def chunk(k,b):return struct.pack(">I",len(b))+k+b+struct.pack(">I",zlib.crc32(k+b)&0xffffffff)
        rgba=raw[:8]+chunk(b"IHDR",struct.pack(">IIBBBBB",4,4,8,6,0,0,0))+raw[33:]
        trns=raw[:33]+chunk(b"tRNS",b"\0"*6)+raw[33:]
        valid=raw[:33]+chunk(b"sRGB",b"\0")+chunk(b"gAMA",struct.pack(">I",45455))+chunk(b"cHRM",struct.pack(">8I",31270,32900,64000,33000,30000,60000,15000,6000))+chunk(b"pHYs",struct.pack(">IIB",100,100,1))+raw[33:]
        self.assertEqual(rgb_png(valid),(4,4))
        bad_metadata=(chunk(b"sRGB",b"\x04"),chunk(b"gAMA",struct.pack(">I",100000)),
                      chunk(b"cHRM",struct.pack(">8I",1,2,3,4,5,6,7,8)),chunk(b"pHYs",struct.pack(">IIB",0,100,1)),chunk(b"pHYs",struct.pack(">IIB",100,100,2)))
        for bad in (raw[:-1],raw[:29]+bytes((raw[29]^1,))+raw[30:],rgba,trns,*(raw[:33]+c+raw[33:] for c in bad_metadata)):
            with self.assertRaises(ValueError):rgb_png(bad)
if __name__=="__main__":unittest.main()
