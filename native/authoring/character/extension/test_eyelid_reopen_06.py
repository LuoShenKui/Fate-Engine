"""Actual installed cold reopen and canonical witness review (source unchanged)."""
import bpy,sys,json,hashlib,addon_utils,importlib
from pathlib import Path
module="bl_ext.fate_local.fate_authoring";assert addon_utils.check(module)==(True,True)
ext=importlib.import_module(module);lid=ext.eyelid;retopo=ext.retopo
assert lid.audit is retopo.audit and lid.edge is retopo.edge and lid.canonical is retopo.canonical
source,witness,receipt,out=map(Path,sys.argv[sys.argv.index("--")+1:])
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
before=sha(source);wsha=sha(witness)
doc=json.loads(witness.read_text());assert doc.pop("source_blend_sha256")==before
bpy.ops.wm.open_mainfile(filepath=str(source),use_scripts=False)
o=bpy.context.scene.objects[doc["mesh_object"]]
r=lid.review(o,doc,"Artist_Blink",bpy.context.scene.objects["Synthetic_EyeProxy_L"],bpy.context.scene.objects["Synthetic_EyeProxy_R"])
# Canonical review carries actual explicit tuple pairs; JSON has lists.
# Compare exact serialized witness, not Python container representation.
old=json.loads(receipt.read_text())["positive"]
assert json.loads(json.dumps(r,allow_nan=False))==old, [(k,retopo.canonical(r[k]),retopo.canonical(old[k])) for k in r if retopo.canonical(r[k])!=retopo.canonical(old[k])]
assert retopo.canonical(r)==retopo.canonical(old) and sha(source)==before and sha(witness)==wsha
assert all(hasattr(bpy.types.Scene,k) for k in ext._scene_props)
with out.open("x") as f:json.dump({"actual_installed_extension":"0.6.0","source_sha256":before,"exact_witness_sha256":wsha,"exact_cold_review":True,"sample_count":r["sample_count"],"source_unchanged":True,"artist_accepted":False,"runtime_accepted":False},f,indent=2)
print("FATE_0.6_ACTUAL_EYELID_COLD_PASS")
