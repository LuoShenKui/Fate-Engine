"""Use the existing exact signed synthetic alpha fixture on disposable copies."""
import hashlib,json,shutil,subprocess,sys,tempfile
from pathlib import Path

def stage_local(repo,dst):
    subprocess.run([sys.executable,str(Path(__file__).with_name("make_eye_overlay_order_fixture.py")),str(repo),str(dst)],check=True)
    fixture=dst/"native/fixtures"
    source=fixture/"overlay-ordinary.project.json"
    # Relocate exact consumed dependencies beneath descriptor root for
    # portable full closure. Runtime GLB/material bytes remain unchanged.
    shutil.copytree(dst/"systems/brick/packages/door",fixture/"door")
    shutil.copy2(dst/"style/profiles/anime/programmable-cel-v1.json",fixture/"programmable-cel-v1.json")
    lock=fixture/"navigation.brick.lock.json"
    locks=json.loads(lock.read_text())
    locks["packages"][0]["source"]["uri"]="file://door"
    lock.write_text(json.dumps(locks,indent=2)+"\n")
    document=json.loads(source.read_text())
    document["anime_ramp_profile"]="programmable-cel-v1.json"
    source.write_text(json.dumps(document,indent=2)+"\n")
    return fixture,source,document

def main():
    if len(sys.argv)!=3:raise SystemExit("usage: runner repo editor_test")
    repo,test=map(Path,sys.argv[1:])
    with tempfile.TemporaryDirectory(prefix="fate-edit-eye-overlay-positive-") as tmp:
        _,source,_=stage_local(repo,Path(tmp)/"fixture")
        # Establish actual local Open seal and successful publication before
        # the separate fixture probes callback-induced dependency drift.
        subprocess.run([str(test),str(source),"--positive-first"],check=True)
    with tempfile.TemporaryDirectory(prefix="fate-edit-eye-overlay-") as tmp:
        fixture,source,document=stage_local(repo,Path(tmp)/"fixture")
        legacy=json.loads((fixture/"overlay-ordinary.material.json").read_text())
        legacy["materials"]["Overlay.Red"]["artist_legacy_note"]="must not silently disappear"
        profile=fixture/"legacy-note.material.json"
        payload=(json.dumps(legacy,indent=2)+"\n").encode()
        profile.write_bytes(payload)
        document["character"]["material_profile"]={"path":profile.name,"sha256":hashlib.sha256(payload).hexdigest()}
        legacy_project=fixture/"legacy-note.project.json"
        legacy_project.write_text(json.dumps(document,indent=2)+"\n")
        subprocess.run([str(test),str(legacy_project),"--legacy-note"],check=True)
        subprocess.run([str(test),str(source)],check=True)
if __name__=="__main__":main()
