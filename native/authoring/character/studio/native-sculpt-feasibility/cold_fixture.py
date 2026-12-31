import bpy,sys,json,hashlib
from pathlib import Path
D=Path(sys.argv[sys.argv.index("--")+1]);r=json.loads((D/"save-complete.json").read_text())
o=bpy.data.objects["NativeStrokeSyntheticSphere"]
digest=lambda x:hashlib.sha256(json.dumps(x,separators=(",",":")).encode()).hexdigest()
assert o.mode=="OBJECT" and len(o.data.vertices)==r["vertices"] and len(o.data.polygons)==r["polygons"]
assert digest([[float(x) for x in v.co] for v in o.data.vertices])==r["point_sha256"]
assert digest([list(p.vertices) for p in o.data.polygons])==r["topology_sha256"]
assert not o.modifiers and o.data.users==1 and not o.library
(D/"cold.json").write_text(json.dumps({"cold_exact_editable_mesh":True,"source_sha256":hashlib.sha256(Path(bpy.data.filepath).read_bytes()).hexdigest()},indent=2))
