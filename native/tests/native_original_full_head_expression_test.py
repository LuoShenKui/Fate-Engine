"""Optional genuine B05 full-head v3 expression regression, private archives."""
import copy
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

AUTH=Path(__file__).resolve().parents[1]/"authoring/character"
sys.path.insert(0,str(AUTH))
from migrate_original_full_head_expressions import migrate,primitive,sha
from preflight_original_dcc_glb import GLB


def reject_invalid_inputs(base,legacy,smile,receipt):
    """Real actual input stream mutations, not mock expression reconstruction."""
    def rejected(a,b,c,r,why):
        try:migrate(a,b,c,r)
        except ValueError as e:assert why.lower() in str(e).lower(),str(e)
        else:raise AssertionError("Wrong full-head source accepted: "+why)
    rejected(base[:-1]+bytes([base[-1]^1]),legacy,smile,receipt,"exact original")
    rejected(base,legacy[:-1]+bytes([legacy[-1]^1]),smile,receipt,"exact original")
    r=copy.deepcopy(receipt);r["smile_glb_sha256"]="0"*64
    rejected(base,legacy,smile,r,"receipt")
    g=GLB(smile);_,_,mesh,p=primitive(g,"Fate_Head_Base_v01")
    def corrupt(i):
        a=g.doc["accessors"][i]
        d=a["sparse"]["values"] if "sparse" in a else a
        _,start,_=g.view(d["bufferView"])
        off=28+struct.unpack_from("<I",smile,12)[0]+start+d.get("byteOffset",0)
        raw=bytearray(smile);x=struct.unpack_from("<f",raw,off)[0]
        struct.pack_into("<f",raw,off,x+.001)
        return bytes(raw)
    for i,why in ((p["attributes"]["POSITION"],"neutral geometry"),
                  (p["targets"][0]["POSITION"],"identity target")):
        altered=corrupt(i);r=copy.deepcopy(receipt);r["smile_glb_sha256"]=sha(altered)
        rejected(base,legacy,altered,r,why)
    print("Five wrong original/legacy hash, receipt, neutral and identity source mutations rejected.")


def run(blender,source_blend,base,template,cook,probe):
    with tempfile.TemporaryDirectory(prefix="fate-original-full-head-") as folder:
        d=Path(folder)
        project=template/"physical-template.project.json"
        actor=json.loads(project.read_text())["character"]
        manifest=template/actor["asset_manifest"]
        legacy=manifest.parent/json.loads(manifest.read_text())["runtime"]["entry"]
        before={p:sha(p.read_bytes()) for p in (source_blend,base,legacy,project)}
        def call(*args):
            p=subprocess.run(list(map(str,args)),capture_output=True,text=True,timeout=240)
            if p.returncode:raise RuntimeError(p.stdout[-6000:]+p.stderr[-6000:])
            return p.stdout
        smile=d/"smile"
        call(blender,"-b",source_blend,"--disable-autoexec","-t","2","--python-exit-code","2",
             "--python",AUTH/"author_original_full_head_smile.py","--",base,smile)
        raw=(smile/"smile-source.glb").read_bytes();r=json.loads((smile/"smile-authoring-receipt.json").read_text())
        reject_invalid_inputs(base.read_bytes(),legacy.read_bytes(),raw,r)
        full=d/"full"
        call(sys.executable,"-B",AUTH/"migrate_original_full_head_expressions.py",base,legacy,smile,full)
        call(sys.executable,"-B",AUTH/"verify_original_full_head_contact.py",full/"character.glb",d/"aperture.json")
        editable=d/"editable";call(sys.executable,"-B",AUTH/"stage_original_dcc_physical_source.py",template,full,editable)
        source=editable/"dcc-source.project.json";glb=full/"character.glb";digest=sha(glb.read_bytes())
        review=json.loads(call(cook,"review",source,project,digest));out=d/"cooked"
        done=json.loads(call(cook,"cook",source,project,digest,review["review_sha256"],out))
        assert done["native_cook_verified"] and done["native_loader_verified"] and not done["visual_accepted"]
        print(call(probe,base,legacy,glb,out/"cooked.project.json").strip())
        assert all(sha(p.read_bytes())==h for p,h in before.items())
    print("Actual original B05 editable smile, exact B25 blink v3 migration, contact, native source/Cook regression passed.")

if __name__=="__main__":run(sys.argv[1],*map(lambda p:Path(p).resolve(strict=True),sys.argv[2:]))
