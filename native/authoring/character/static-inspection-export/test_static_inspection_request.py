import copy,tempfile,unittest
from pathlib import Path
from static_inspection_request import *
def request(b):
    return {"schema":SCHEMA,"source_sha256":sha(b),"skin_raw_faces":[0,2],"roles":[{"role":role,"object":"node"+str(i),"material":"mat"+str(i),"raw_sha256":sha(bytes([i])),"evaluated_sha256":sha(bytes([i,1])),"png_sha256":sha(bytes([i,2])),"raw_face_count":3} for i,role in enumerate(ROLES)]}
class Test(unittest.TestCase):
    def test_schema_refusals(self):
        for change in (lambda r:r["skin_raw_faces"].append(2),lambda r:r["skin_raw_faces"].append(True),lambda r:r["skin_raw_faces"].append(3),lambda r:r["roles"][1].update(role="Skin"),lambda r:r["roles"][1].update(object=r["roles"][0]["object"]),lambda r:r["roles"][1].update(png_sha256=r["roles"][0]["png_sha256"]),lambda r:r["roles"][0].update(raw_sha256="bad"),lambda r:r.update(extra=True)):
            r=request(b"abstract");change(r)
            with self.assertRaises(ValueError):validate(r)
    def test_static_dependencies_and_sampling(self):
        rows=request(b"abstract")["roles"]
        objects={row["object"]:{"type":"MESH","parent":None,"dynamic":False,"linked":False} for row in rows}
        objects[rows[1]["object"]]["parent"]=rows[0]["object"]
        objects["camera"]={"type":"CAMERA","parent":None,"dynamic":False,"linked":False}
        validate_static_dependencies(rows,objects)
        for edit in (lambda o:o["node0"].update(parent="camera"),lambda o:o["node1"].update(parent="node2"),lambda o:o["node0"].update(dynamic=True),lambda o:o["camera"].update(linked=True),lambda o:o["camera"].update(type="ARMATURE"),lambda o:o["camera"].update(parent="node0")):
            bad=copy.deepcopy(objects);edit(bad)
            with self.assertRaises(ValueError):validate_static_dependencies(rows,bad)
        validate_texture_sampling("FLAT","REPEAT","Linear")
        for bad in (("BOX","REPEAT","Linear"),("FLAT","CLIP","Linear"),("FLAT","REPEAT","Closest"),("FLAT","REPEAT","Cubic")):
            with self.assertRaises(ValueError):validate_texture_sampling(*bad)
    def test_source_request_and_output(self):
        with tempfile.TemporaryDirectory() as t:
            p=Path(t);d=p/"inputs";d.mkdir();s=d/"abstract.blend";s.write_bytes(b"abstract");r=request(s.read_bytes());q=d/"request.json";q.write_bytes(canonical(r));pin=sha(q.read_bytes())
            self.assertEqual(read_request(s,q,pin),r);verify_live_cold(r,r["roles"])
            changed=copy.deepcopy(r["roles"]);changed[0]["evaluated_sha256"]="0"*64
            with self.assertRaises(ValueError):verify_live_cold(r,changed)
            with self.assertRaises(ValueError):read_request(s,q,"0"*64)
            out=p/"output";reserve_output(s,q,out)
            with self.assertRaises(ValueError):reserve_output(s,q,out)
            with self.assertRaises(ValueError):reserve_output(s,q,d/"wrong")
            exclusive(out/"receipt",b"abstract")
            with self.assertRaises(FileExistsError):exclusive(out/"receipt",b"other")
            s.write_bytes(b"stale")
            with self.assertRaises(ValueError):read_request(s,q,pin)
if __name__=="__main__":unittest.main()
