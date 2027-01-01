"""Independent authored abstract witness; no witness extracted from tested GLB."""
import copy
import json
import struct
import unittest
from make_generic_multisurface_probe import make
from verify_generic_multisurface_glb import SCHEMA,sha,verify

def blob(doc):return json.dumps(doc,separators=(",",":"),allow_nan=False).encode()
def t(x=0,y=0,z=0):return [1,0,0,0,0,1,0,0,0,0,1,0,x,y,z,1]
def witness(shared):
    # Independent abstract source specification; never reads exported GLB.
    body,left,right=(0,0,0) if shared else (2,1,3)
    row=lambda i,n,k,p,w:{"id":i,"node":n,"kind":k,"parent":p,"world":w}
    nodes=[row("rig","rig","structural",None,t()),
           row("root","structural:root","structural","rig",t()),
           row("trunk","joint:trunk","deform","root",t(0,1)),
           row("branch","joint:branch","deform","trunk",t(0,2)),
           row("left-j","joint:left","deform","trunk",t(-1,1)),
           row("right-j","joint:right","deform","trunk",t(1,1)),
           row("body","surface:body","surface","rig",t(body)),
           row("left","surface:left","surface","body",t(left)),
           row("right","surface:right","surface","body",t(right))]
    surfaces=[]
    for owner,allowed,ex in (("body",["trunk","branch"],None),("left",["left-j"],"left-j"),("right",["right-j"],"right-j")):
        weights=[{allowed[0]:1} for _ in range(3)]
        if owner=="body":weights[1]={"trunk":.5,"branch":.5}
        verts=[{"position":p,"normal":[0,0,1],"uv":uv,"weights":w} for p,uv,w in zip(
            [[0,0,0],[.25,0,0],[0,.25,0]],[[0,0],[1,0],[0,1]],weights)]
        surfaces.append({"id":owner+"-surface","node":owner,"palette":["right-j","branch","left-j","trunk"] if shared else allowed,
                         "allowed":allowed,"exclusive":ex,"material":{"name":owner,"base_color":[1,1,1,1]},
                         "vertices":verts,"triangles":[[0,1,2]]})
    # Digest of independently authored abstract spec, not a real .blend.
    content={"nodes":nodes,"surfaces":surfaces}
    return {"schema":SCHEMA,"source_kind":"abstract-authored","source_sha256":sha(blob(content)),**content}

def decode(raw):
    n=struct.unpack_from("<I",raw,12)[0];return json.loads(raw[20:20+n]),bytearray(raw[28+n:])
def encode(d,b):
    j=blob(d);j+=b" "*((-len(j))%4)
    return struct.pack("<III",0x46546c67,2,12+8+len(j)+8+len(b))+struct.pack("<II",len(j),0x4e4f534a)+j+struct.pack("<II",len(b),0x004e4942)+b
def acc_offset(d,i):
    a=d["accessors"][i];return d["bufferViews"][a["bufferView"]].get("byteOffset",0)+a.get("byteOffset",0)
def write_row(d,b,accessor,fmt,values,row=0):
    size=struct.calcsize("<"+fmt);struct.pack_into("<"+fmt,b,acc_offset(d,accessor)+row*size,*values)
def attrs(d,mesh):return d["meshes"][mesh]["primitives"][0]["attributes"]

class Review(unittest.TestCase):
    def check(self,raw,w):
        wr=blob(w);return verify(raw,wr,sha(raw),sha(wr))
    def bad(self,mutation,shared=False):
        raw=make(shared);d,b=decode(raw);mutation(d,b)
        with self.assertRaises(ValueError):self.check(encode(d,b),witness(shared))
    def test_positive(self):
        for shared in (False,True):
            with self.subTest(shared=shared):
                raw=make(shared);w=witness(shared);r=self.check(raw,w)
                self.assertEqual((r["nodes"],r["surfaces"],r["skins"],r["vertices"],r["triangles"],r["corner_matches"]),(9,3,1 if shared else 3,9,3,9))
                self.assertTrue(r["raw_source_witness_matched"]);self.assertFalse(r["native_import_verified"]);self.assertFalse(r["production_admitted"])
                self.assertEqual(r,self.check(raw,w))
    def test_bad_pins(self):
        raw=make();w=blob(witness(False))
        for g,ws in (("0"*64,sha(w)),(sha(raw),"0"*64)):
            with self.assertRaises(ValueError):verify(raw,w,g,ws)
    def test_unskinned_and_extra_node(self):
        self.bad(lambda d,b:d["nodes"][0].pop("skin"))
        self.bad(lambda d,b:d["nodes"].append({"name":"hidden"}))
        self.bad(lambda d,b:d["nodes"][0].update(name="surface:left"))
        self.bad(lambda d,b:d["scenes"][0]["nodes"].append(3))
        self.bad(lambda d,b:d["nodes"][2]["children"].append(0))
    def test_unused_assets(self):
        for field in ("meshes","skins","materials","accessors","bufferViews"):
            with self.subTest(field=field):self.bad(lambda d,b,f=field:d[f].append(copy.deepcopy(d[f][0])))
    def test_hidden_binary_bytes(self):
        self.bad(lambda d,b:(b.extend(b"junk"),d["buffers"][0].update(byteLength=len(b))))
        self.bad(lambda d,b:d["bufferViews"][0].update(byteLength=d["bufferViews"][0]["byteLength"]+4))
        def pad(d,b):
            # First index view has six bytes; generator pads it to four alignment.
            v=d["bufferViews"][d["accessors"][d["meshes"][0]["primitives"][0]["indices"]]["bufferView"]]
            b[v["byteOffset"]+v["byteLength"]]=1
        self.bad(pad)
    def test_alias_and_skin_palette(self):
        self.bad(lambda d,b:d["nodes"][0].update(mesh=1))
        self.bad(lambda d,b:d["skins"][0]["joints"].__setitem__(0,2))
        self.bad(lambda d,b:d["skins"][0]["joints"].__setitem__(0,5))
        self.bad(lambda d,b:d["skins"][0].update(skeleton=4))
        self.bad(lambda d,b:d["nodes"][6].update(translation=[1,0,0]),True)
    def test_inverse_binds(self):
        self.bad(lambda d,b:write_row(d,b,d["skins"][1]["inverseBindMatrices"],"16f",t(0,-1,0)))
        self.bad(lambda d,b:write_row(d,b,d["skins"][0]["inverseBindMatrices"],"16f",t(3,-2,0),0))
    def test_raw_weights(self):
        self.bad(lambda d,b:write_row(d,b,attrs(d,0)["WEIGHTS_0"],"4f",(.99,0,0,0)))
        self.bad(lambda d,b:write_row(d,b,attrs(d,0)["JOINTS_0"],"4H",(1,2,0,0)))
        self.bad(lambda d,b:write_row(d,b,attrs(d,0)["WEIGHTS_0"],"4f",(.5,.5,0,0)))
        self.bad(lambda d,b:write_row(d,b,attrs(d,0)["JOINTS_0"],"4H",(1,1,0,0),1))
        self.bad(lambda d,b:write_row(d,b,attrs(d,1)["WEIGHTS_0"],"4f",(float("nan"),0,0,0)))
        self.bad(lambda d,b:write_row(d,b,attrs(d,0)["JOINTS_0"],"4H",(2,0,0,0)),True)
        self.bad(lambda d,b:write_row(d,b,attrs(d,2)["JOINTS_0"],"4H",(2,0,0,0)),True)
    def test_geometry_uv_winding(self):
        self.bad(lambda d,b:write_row(d,b,attrs(d,0)["POSITION"],"3f",(0,.125,0)))
        self.bad(lambda d,b:write_row(d,b,attrs(d,1)["NORMAL"],"3f",(0,1,0)))
        self.bad(lambda d,b:write_row(d,b,attrs(d,2)["TEXCOORD_0"],"2f",(.25,0)))
        self.bad(lambda d,b:write_row(d,b,d["meshes"][2]["primitives"][0]["indices"],"3H",(0,2,1)))
        self.bad(lambda d,b:write_row(d,b,d["meshes"][2]["primitives"][0]["indices"],"3H",(0,0,1)))
    def test_unsupported(self):
        self.bad(lambda d,b:d.update(images=[]))
        self.bad(lambda d,b:d["materials"][0].update(alphaMode="BLEND"))
        self.bad(lambda d,b:d["materials"][0].update(normalTexture={"index":0}))
        self.bad(lambda d,b:attrs(d,0).update(JOINTS_1=0))
        self.bad(lambda d,b:d["nodes"][4].update(scale=[2,1,1]))
    def test_strict_optional_metadata(self):
        for field in ("scenes","meshes","skins"):
            self.bad(lambda d,b,f=field:d[f][0].update(name={"hidden":[1,2]}))
            self.bad(lambda d,b,f=field:d[f][0].update(name="x"*129))
        self.bad(lambda d,b:d["accessors"][attrs(d,0)["POSITION"]].pop("min"))
        self.bad(lambda d,b:d["accessors"][attrs(d,0)["POSITION"]].pop("max"))
        self.bad(lambda d,b:d["bufferViews"][0].update(byteStride=64))
        self.bad(lambda d,b:d["bufferViews"][0].update(target=34962))
        self.bad(lambda d,b:d["bufferViews"][d["accessors"][d["meshes"][0]["primitives"][0]["indices"]]["bufferView"]].update(target=34962))
        self.bad(lambda d,b:d["bufferViews"][d["accessors"][attrs(d,0)["POSITION"]]["bufferView"]].update(target=34963))
        self.bad(lambda d,b:attrs(d,0).update(NORMAL=attrs(d,0)["POSITION"]))
        # Invalid raw buffers must fail cleanly before existing GLB reader.
        self.bad(lambda d,b:d.update(buffers=[]))
        self.bad(lambda d,b:d["buffers"][0].pop("byteLength"))
        self.bad(lambda d,b:d["buffers"][0].update(byteLength=True))
        self.bad(lambda d,b:d["buffers"][0].update(uri="external.bin"))
        # Valid bounded optional names and exact semantic target remain supported.
        d,b=decode(make())
        for f in ("scenes","meshes","skins"):d[f][0]["name"]="Reviewed "+f
        d["bufferViews"][d["accessors"][attrs(d,0)["POSITION"]]["bufferView"]]["target"]=34962
        d["bufferViews"][d["accessors"][d["meshes"][0]["primitives"][0]["indices"]]["bufferView"]]["target"]=34963
        self.assertTrue(self.check(encode(d,b),witness(False))["raw_source_witness_matched"])
    def test_dense_view_and_vertex_alignment(self):
        # Actual POSITION and NORMAL are adjacent dense view ranges. Merge
        # both into a single fully covered vertex view without stride; former
        # category-only/byte-coverage checks alone would accept this.
        def merged(d,b):
            p=d["accessors"][attrs(d,0)["POSITION"]];n=d["accessors"][attrs(d,0)["NORMAL"]]
            pi,ni=p["bufferView"],n["bufferView"];pv,nv=d["bufferViews"][pi],d["bufferViews"][ni]
            self.assertEqual(pv["byteOffset"]+pv["byteLength"],nv["byteOffset"])
            n["byteOffset"]=pv["byteLength"];pv["byteLength"]+=nv["byteLength"];n["bufferView"]=pi
            d["bufferViews"].pop(ni)
            for a in d["accessors"]:
                if a["bufferView"]>ni:a["bufferView"]-=1
        self.bad(merged)
        # Move the uint16 JOINTS view by 2 bytes, preserving all component
        # alignment, payload, remaining 4-aligned views and legal zero padding.
        def misaligned(d,b):
            a=d["accessors"][attrs(d,0)["JOINTS_0"]];vi=a["bufferView"];v=d["bufferViews"][vi]
            start,size=v["byteOffset"],v["byteLength"];self.assertEqual(start%4,0)
            b[start:start]=b"\x00\x00";b[start+2+size:start+2+size]=b"\x00\x00"
            v["byteOffset"]+=2
            for i,q in enumerate(d["bufferViews"]):
                if i!=vi and q["byteOffset"]>start:q["byteOffset"]+=4
            d["buffers"][0]["byteLength"]+=4
        raw=make();d,b=decode(raw);misaligned(d,b)
        with self.assertRaisesRegex(ValueError,"4-byte alignment"):self.check(encode(d,b),witness(False))
        d,b=decode(raw);merged(d,b)
        with self.assertRaisesRegex(ValueError,"one distinct accessor"):self.check(encode(d,b),witness(False))
    def test_bad_external_witness(self):
        raw=make();original=witness(False)
        def invalid(fn):
            w=copy.deepcopy(original);fn(w)
            with self.assertRaises(ValueError):self.check(raw,w)
        invalid(lambda w:w["nodes"][1].update(parent="missing"))
        invalid(lambda w:w["nodes"][1].update(parent="trunk"))
        invalid(lambda w:w["surfaces"][1].update(exclusive="right-j"))
        invalid(lambda w:w["surfaces"][1]["vertices"][0].update(weights={"right-j":1}))
        invalid(lambda w:w["surfaces"][0]["vertices"][1].update(weights={"trunk":1}))
        invalid(lambda w:w["surfaces"][0]["triangles"].append([0,1,2]))
        invalid(lambda w:w["surfaces"][0]["vertices"][0].update(position=[0,0,.25]))
    def test_duplicate_json(self):
        raw=make();w=blob(witness(False));bad=b'{"schema":"duplicate",'+w[1:]
        with self.assertRaises(ValueError):verify(raw,bad,sha(raw),sha(bad))
        d,b=decode(raw);j=blob(d);j=b'{"asset":{},'+j[1:];j+=b" "*((-len(j))%4)
        wrong=struct.pack("<III",0x46546c67,2,12+8+len(j)+8+len(b))+struct.pack("<II",len(j),0x4e4f534a)+j+struct.pack("<II",len(b),0x004e4942)+b
        with self.assertRaises(ValueError):self.check(wrong,witness(False))

if __name__=="__main__":unittest.main()
