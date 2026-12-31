"""Actual head-only Workbench four-view diagnostic from CC0 reference."""
import bpy,sys,json,hashlib,struct
from pathlib import Path
source,receipt,out=map(Path,sys.argv[sys.argv.index("--")+1:]);out.mkdir(exist_ok=False)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(source);r=json.loads(receipt.read_text());assert before==r["private_head_only_source_sha256"]
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False);s=bpy.context.scene
objs=[o for o in s.objects if o.type=="MESH"];assert len(objs)==1 and objs[0].name=="JumpJun_CC0_ActualHead_Reference"
rows=[]
for v in ("front","quarter","profile","rear"):
 cam=s.objects["JumpJun_"+v];s.camera=cam;bpy.context.view_layer.update()
 fn=out/(v+".png");s.render.filepath=str(fn);bpy.ops.render.render(write_still=True)
 hdr=fn.read_bytes()[:24];assert hdr[:8]==b"\x89PNG\r\n\x1a\n"and struct.unpack(">II",hdr[16:24])==(720,720)
 rows.append({"view":v,"image_sha256":sha(fn),"camera_matrix":[list(row)for row in cam.matrix_world],"ortho_scale":cam.data.ortho_scale})
assert sha(source)==before
(out/"receipt.json").write_text(json.dumps({"kind":"actual_jumpjun_cc0_head_only_workbench_four_views","source_sha256":before,"head_only":True,"no_body_images":True,"source_unchanged":True,"actual_frames":rows,"reference_only":True,"native_or_art_acceptance":False},indent=2))
