"""Abstract original source rows, not human geometry or pigment."""
import copy,json,struct,unittest,zlib
from static_inspection_export import export,sha,SCHEMA,ROLES
def png(rgb):
 def chunk(k,b):return struct.pack(">I",len(b))+k+b+struct.pack(">I",zlib.crc32(k+b)&0xffffffff)
 return b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",1,1,8,2,0,0,0))+chunk(b"IDAT",zlib.compress(b"\0"+bytes(rgb)))+chunk(b"IEND",b"")
def fixture():
 s="a"*64;m={"schema":"fate.static-inspection.explicit-l2-mask.v1","source_sha256":s,"evaluated_l2_sha256":"b"*64,"skin_triangles":[0,1]}
 im={r:png((10+i,20,30)) for i,r in enumerate(ROLES)}
 def c(i,p,uv):return {"vertex":i,"position":p,"normal":[0,0,1],"uv":uv}
 a=c(0,[0,0,0],[0,0]);b=c(1,[.1,0,0],[1,0]);cc=c(2,[0,.1,0],[0,1]);d=c(3,[.1,.1,0],[1,1]);seam=copy.deepcopy(b);seam["uv"]=[.5,0]
 tris=[{"triangle":0,"corners":[a,b,cc]},{"triangle":1,"corners":[seam,d,cc]}]
 w={"schema":SCHEMA,"source_sha256":s,"evaluated_l2_sha256":"b"*64,"mask_sha256":sha(json.dumps(m,sort_keys=True,separators=(",",":")).encode()),"surfaces":[]}
 for i,r in enumerate(ROLES):
  w["surfaces"].append({"role":r,"node":"node"+str(i),"material":"mat"+str(i),"image_sha256":sha(im[r]),"mirrored":i==1,"source_triangle_count":2 if i==0 else 1,"triangles":copy.deepcopy(tris if i==0 else tris[:1])})
 return w,m,im
class Test(unittest.TestCase):
 def test_seam_mirror(self):
  w,m,i=fixture();raw,p=export(w,m,i);n=struct.unpack_from("<I",raw,12)[0];d=json.loads(raw[20:20+n]);binary=raw[28+n:]
  self.assertEqual(p["role_counts"]["Skin"]["export_vertices"],5)
  self.assertEqual(len(d["nodes"]),3);self.assertTrue(all(set(x)=={"name","mesh"} for x in d["nodes"]))
  # Independently decode the actual second triangle's stored winding and positions.
  prim=d["meshes"][1]["primitives"][0]
  a=d["accessors"][prim["attributes"]["POSITION"]];v=d["bufferViews"][a["bufferView"]]
  self.assertAlmostEqual(struct.unpack_from("<3f",binary,v["byteOffset"]+12)[2],-.1)
  self.assertEqual(set(prim["attributes"]),{"POSITION","NORMAL","TEXCOORD_0"})
 def test_refusals(self):
  for change in (lambda w,m,i:i.update(RightEye=i["LeftEye"]),lambda w,m,i:w["surfaces"][0]["triangles"].pop(),
   lambda w,m,i:w["surfaces"][0]["triangles"][0]["corners"][0].update(position=[129,0,0]),
   lambda w,m,i:w["surfaces"][1]["triangles"][0]["corners"][0].update(normal=[0,0,0]),
   lambda w,m,i:w.update(mask_sha256="0"*64),lambda w,m,i:i.update(Skin=b"not png")):
   w,m,i=fixture();change(w,m,i)
   with self.assertRaises(ValueError):export(w,m,i)
 def test_specific_geometry_and_crc(self):
  w,m,i=fixture();bad=bytearray(i["Skin"]);bad[29]^=1;i["Skin"]=bytes(bad);w["surfaces"][0]["image_sha256"]=sha(i["Skin"])
  with self.assertRaisesRegex(ValueError,"PNG CRC"):export(w,m,i)
  w,m,i=fixture();w["surfaces"][0]["triangles"][1]["corners"][0]["position"]=[.11,0,0]
  with self.assertRaisesRegex(ValueError,"Conflicting position"):export(w,m,i)
  w,m,i=fixture()
  for j,c in enumerate(w["surfaces"][0]["triangles"][1]["corners"]):c["vertex"]=10+j
  with self.assertRaisesRegex(ValueError,"Disconnected"):export(w,m,i)
if __name__=="__main__":unittest.main()
