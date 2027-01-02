import json,tempfile,unittest
from pathlib import Path
from static_inspection_request import SCHEMA,canonical,sha,exclusive
from static_inspection_export import export
from static_inspection_raw_check import raw_check
from static_inspection_artist_revision import make_revision,publish_revision,MARKER
from test_static_inspection_export import fixture
def setup(root):
    iroot=root/"inputs";iroot.mkdir();qroot=root/"request";qroot.mkdir();out=root/"output";out.mkdir(mode=0o700)
    source=iroot/"abstract.blend";source.write_bytes(b"abstract saved source fixture")
    w,m,images=fixture();w["source_sha256"]=m["source_sha256"]=sha(source.read_bytes());w["mask_sha256"]=sha(canonical(m))
    r={"schema":SCHEMA,"source_sha256":w["source_sha256"],"skin_raw_faces":[0,1],"roles":[{"role":s["role"],"object":s["node"],"material":s["material"],"raw_sha256":"a"*64,"evaluated_sha256":w["evaluated_l2_sha256"],"png_sha256":s["image_sha256"],"raw_face_count":s["source_triangle_count"]} for s in w["surfaces"]]}
    request=qroot/"request.json";request.write_bytes(canonical(r));request_sha=sha(request.read_bytes())
    raw,ser=export(w,m,images);receipt={"kind":"local unsigned static inspection","source_sha256":w["source_sha256"],"request_sha256":request_sha,"mask_sha256":sha(canonical(m)),"witness_sha256":sha(canonical(w)),"serializer":ser,"actual_raw_proof":raw_check(raw,w,images),"native_verified":False,"stageable":False,"art_accepted":False}
    for n,b in (("selection.json",canonical(m)),("measured.json",canonical(w)),("inspection.glb",raw),("receipt.json",canonical(receipt))):exclusive(out/n,b)
    frame={"pivot":[.05,0,-.05],"radius":.4,"front":"+z"}
    return source,request,request_sha,out,frame
class Test(unittest.TestCase):
    def test_actual_manifest_marker(self):
        with tempfile.TemporaryDirectory() as d:
            source,request,pin,out,frame=setup(Path(d));m=make_revision(source,request,pin,out,frame)
            digest=publish_revision(source,request,pin,out,frame);actual=(out/MARKER).read_bytes()
            self.assertEqual(sha(actual),digest);self.assertEqual(json.loads(actual),m)
            self.assertEqual(m["source"]["path"],str(source));self.assertEqual(m["request"]["path"],str(request))
            self.assertTrue(m["unsigned"]);self.assertFalse(m["native_verified"] or m["stageable"] or m["art_accepted"])
            self.assertEqual(set(m["files"]),{"selection.json","measured.json","inspection.glb","receipt.json"})
            with self.assertRaises(ValueError):publish_revision(source,request,pin,out,frame)
    def test_metric_and_stale_refusal(self):
        with tempfile.TemporaryDirectory() as d:
            source,request,pin,out,frame=setup(Path(d))
            for bad in ({"pivot":[0,0,0],"radius":.15,"front":"+z"},{"pivot":[2,0,0],"radius":.4,"front":"+z"},{"pivot":[.05,0,-.05],"radius":.4,"front":"x"},{"pivot":[.05,0,-.05],"radius":True,"front":"+z"}):
                with self.assertRaises(ValueError):publish_revision(source,request,pin,out,bad)
                self.assertFalse((out/MARKER).exists())
            source.write_bytes(b"stale")
            with self.assertRaises(ValueError):publish_revision(source,request,pin,out,frame)
            self.assertFalse((out/MARKER).exists())
    def test_exact_receipt_and_file_custody(self):
        with tempfile.TemporaryDirectory() as d:
            source,request,pin,out,frame=setup(Path(d));p=out/"receipt.json";original=p.read_bytes()
            for change in (lambda c:c.update(native_verified=True),lambda c:c["serializer"]["role_counts"]["Skin"].update(export_vertices=1),lambda c:c["actual_raw_proof"]["Skin"].update(indices_exact=False)):
                c=json.loads(original);change(c);p.write_bytes(canonical(c))
                with self.assertRaises(ValueError):publish_revision(source,request,pin,out,frame)
                self.assertFalse((out/MARKER).exists())
            p.write_bytes(original);(out/"extra").write_bytes(b"unexpected")
            with self.assertRaises(ValueError):publish_revision(source,request,pin,out,frame)
            self.assertFalse((out/MARKER).exists())
if __name__=="__main__":unittest.main()
