#!/usr/bin/env python3
"""Exercise the native manifest weight-limit contract on existing camera fixture.

This fixture tests declared limit enforcement; it is not a geometry certificate
or a substitute for the real authoring topology guard.
"""
from pathlib import Path
import copy,hashlib,json,subprocess,sys
p=Path(sys.argv[1]).resolve();runtime=Path(sys.argv[2]).resolve();root=p.parent
cfg=json.loads(p.read_text());ch=cfg["character"];m=root/ch["asset_manifest"];meta=json.loads(m.read_text())
v=json.loads((root/ch["material_profile"]["path"]).read_text())
slot="F00_000_00_Face_00_SKIN";target=v["materials"][slot]["camera_morph"]["target"]
meta["camera_morph_guard"]={"version":1,"asset_sha256":meta["runtime"]["sha256"],"slots":{slot:{target:.65}}}
def make(name, peak=.65, mutation=None, invalid_target=False):
    d=copy.deepcopy(cfg);m0=copy.deepcopy(meta);profile=copy.deepcopy(v)
    if mutation:mutation(m0)
    profile["materials"][slot]["camera_morph"]["peak_weight"]=peak
    if invalid_target:profile["materials"][slot]["camera_morph"]["target"]="Camera editor second diagnostic"
    mf=root/(name+".asset.json");mf.write_text(json.dumps(m0)+"\n")
    pm=root/(name+".material.json");pm.write_text(json.dumps(profile)+"\n")
    d["character"]["asset_manifest"]=mf.name;d["character"]["material_profile"]={"path":pm.name,"sha256":hashlib.sha256(pm.read_bytes()).hexdigest()}
    project=root/(name+".project.json");project.write_text(json.dumps(d)+"\n")
    return project
for name,peak,mutation,invalid_target,valid in [
    ("guard-valid",.65,None,False,True),
    ("guard-lower",.45,None,False,True),
    ("guard-over",.66,None,False,False),
    ("guard-target",.65,None,True,False),
    ("guard-wrong-sha",.65,lambda x:x["camera_morph_guard"].update(asset_sha256="0"*64),False,False),
    ("guard-bool",.65,lambda x:x["camera_morph_guard"]["slots"][slot].update({target:True}),False,False),
    ("guard-unknown-material",.65,lambda x:x["camera_morph_guard"]["slots"].update({"unknown":{"x":.5}}),False,False),
    ("guard-legacy",.66,lambda x:x.pop("camera_morph_guard"),False,True)
]:
    out=make(name,peak,mutation,invalid_target)
    result=subprocess.run([runtime,"--check-project",out],text=True,capture_output=True,timeout=30)
    assert (result.returncode==0)==valid,(name,result.stdout,result.stderr)
    if not valid:assert "camera morph guard" in result.stderr.lower() or "topology guard" in result.stderr.lower(),(name,result.stderr)
print("Native camera guard: three valid/legacy cases and five invalid cases passed expected outcomes.")
