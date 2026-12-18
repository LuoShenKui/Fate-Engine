"""Exercise character revision acceptance through the original native loader."""
import hashlib
import json
from pathlib import Path
import struct
import subprocess
import sys


def sha(data):
    return hashlib.sha256(data).hexdigest()


def glb_variant(data, edit):
    magic,version,length,js_size,js_kind=struct.unpack_from("<4sIIII",data)
    assert magic==b"glTF" and version==2 and length==len(data) and js_kind==0x4e4f534a
    model=json.loads(data[20:20+js_size])
    edit(model)
    raw=json.dumps(model,separators=(",",":")).encode()
    raw+=b" "*(-len(raw)%4)
    rest=data[20+js_size:]
    return struct.pack("<4sIIII",magic,version,20+len(raw)+len(rest),len(raw),js_kind)+raw+rest


def main():
    base,root,binary,tool,kernel,editor=map(Path,sys.argv[1:7])
    proj=json.loads(base.read_bytes())
    manifest=base.parent/proj["character"]["asset_manifest"]
    installed=json.loads(manifest.read_bytes())
    installed["asset"].update(type="CharacterAsset",version="1.0.0")
    installed["license"].update(derivatives=True,redistribution=True)
    installed["provenance"]=[{"source":"staged original Shino; CC0 input already pinned"}]
    manifest.write_text(json.dumps(installed),encoding="utf-8")
    original_manifest=manifest.read_bytes()
    original=manifest.parent/installed["runtime"]["entry"]
    content=original.read_bytes()
    source=base.parent/"updated-shino.vrm"
    broken=base.parent/"incompatible-shino.vrm"
    known="F00_000_00_Face_00_SKIN"
    def improve(model):
        slot=next(x for x in model["materials"] if x.get("name")==known)
        slot.setdefault("pbrMetallicRoughness",{})["baseColorFactor"]=[0.92,0.94,0.96,1.0]
        # The editor's fixed overhead camera sees the crown more clearly
        # than the face; author a real RGB change, without touching masks.
        for hair in (m for m in model["materials"] if m.get("name","").startswith("F00_000_Hair")):
            surface=hair.setdefault("pbrMetallicRoughness",{})
            old=surface.get("baseColorFactor",[1.0,1.0,1.0,1.0])
            surface["baseColorFactor"]=[old[0]*0.30,old[1]*0.42,old[2],old[3]]
    def incompatible(model):
        next(x for x in model["materials"] if x.get("name")==known)["name"]="incompatible-with-pinned-material-profile"
    source.write_bytes(glb_variant(content,improve))
    broken.write_bytes(glb_variant(content,incompatible))
    core=[sys.executable,"-B",str(tool),"--root",str(root),"--project",str(base),
          "--runtime",str(binary),"--version","1.0.1"]
    def call(path,extra=(),reject=None):
        r=subprocess.run(core+["--source",str(path),*extra],timeout=60,capture_output=True,text=True)
        if reject is not None:
            assert r.returncode!=0 and reject in r.stderr, r.stdout+r.stderr
            assert manifest.read_bytes()==original_manifest
            return
        assert r.returncode==0,r.stdout+r.stderr
        return json.loads(r.stdout)
    def capture(runtime, project, directory):
        result=subprocess.run([str(runtime),"--capture-looks",str(project),str(directory)],timeout=35,
                              capture_output=True,text=True)
        assert result.returncode==0,result.stdout+result.stderr
        return json.loads((directory/"look-review.json").read_bytes())
    original_look=capture(binary,base,root/"original-looks")
    call(broken,reject="native runtime rejected replacement character project")
    receipt=call(source)
    assert manifest.read_bytes()==original_manifest and not (manifest.parent/receipt["entry"]).exists()
    assert receipt["input_sha256"]==sha(source.read_bytes())
    flags=["--expect-manifest",receipt["expected_manifest_sha256"],"--expect-input",receipt["input_sha256"],
           "--expect-project",receipt["expected_project_closure_sha256"]]
    prior_project=base.read_bytes()
    base.write_bytes(prior_project+b"\n")
    call(source,flags,reject="preview no longer matches")
    base.write_bytes(prior_project)
    call(broken,flags,reject="preview no longer matches")
    assert call(source,flags)==receipt
    added=manifest.parent/receipt["entry"]
    assert added.read_bytes()==source.read_bytes() and original.read_bytes()==content
    after=json.loads(manifest.read_bytes())
    assert after["asset"]==dict(installed["asset"],version="1.0.1")
    assert after["license"]==installed["license"] and after["provenance"]==installed["provenance"]
    assert after["runtime"]["sha256"]==receipt["input_sha256"]
    runtime=subprocess.run([str(binary),"--check-project",str(base)],timeout=30,capture_output=True,text=True)
    assert runtime.returncode==0,runtime.stdout+runtime.stderr
    package=root/"relocated"
    pack=subprocess.run([sys.executable,"-B",str(tool.parent/"stage_native_project.py"),
        "--root",str(root),"--project",str(base),"--runtime",str(binary),"--kernel",str(kernel),
        "--output",str(package),"--verify"],timeout=35,capture_output=True,text=True)
    assert pack.returncode==0,pack.stdout+pack.stderr
    bundle=json.loads((package/"bundle.json").read_bytes())
    entries={f["path"]:f["sha256"] for f in bundle["files"]}
    rel=lambda p: "project/"+p.relative_to(root).as_posix()
    assert entries[rel(added)]==receipt["input_sha256"]
    assert rel(original) not in entries and rel(source) not in entries and rel(broken) not in entries
    packed_look=capture(package/"bin"/"fate_native_room",package/bundle["project"],root/"relocated-looks")
    assert packed_look["character_sha256"]==receipt["input_sha256"] and original_look["character_sha256"]==sha(content)
    for key in ("scene_sha256","recipe_sha256","material_sha256","pose"):
        assert packed_look[key]==original_look[key]
    old_frames={(f["profile"],f["camera"],f["frame"]):f for f in original_look["images"]}
    changed=sum(old_frames[(f["profile"],f["camera"],f["frame"])]["linear_rgba_sha256"]!=f["linear_rgba_sha256"]
                for f in packed_look["images"])
    assert changed>0
    revision=root/"installed-character-manifest.json"
    revision.write_bytes(manifest.read_bytes())
    manifest.write_bytes(original_manifest)
    editor_test=subprocess.run([str(editor),str(base),"--character-reload",str(manifest),str(revision)],
                               timeout=60,capture_output=True,text=True)
    assert editor_test.returncode==0,editor_test.stdout+editor_test.stderr
    assert manifest.read_bytes()==original_manifest
    print(editor_test.stdout.strip())
    print(f"Signed character revision: preview matched, incompatible binding and drift refused; "
          f"only the new VRM is packaged and {changed}/6 original-runtime look frames show it.")


if __name__=="__main__":
    main()
