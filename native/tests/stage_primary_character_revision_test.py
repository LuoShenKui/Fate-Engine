"""Stage only an isolated exact private Cooked Project and selected prepared model."""
import hashlib,json,shutil,sys
from pathlib import Path
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def main(source,next_source,out):
    if out.exists():raise ValueError("Choose new diagnostic folder.")
    src=source.parent;candidate=next_source.parent
    old=json.loads(source.read_text());new=json.loads(next_source.read_text())
    old_manifest=src/old["character"]["asset_manifest"];new_manifest=candidate/new["character"]["asset_manifest"]
    old_m=json.loads(old_manifest.read_text());new_m=json.loads(new_manifest.read_text())
    if old_m["runtime"]["sha256"]==new_m["runtime"]["sha256"]:raise ValueError("Expected distinct independently cooked original assets.")
    for root in (src,candidate):
        if any(p.is_symlink()for p in root.rglob("*")):raise ValueError("Private test input must not contain symlink.")
    shutil.copytree(src,out)
    folder=out/"reviewed-character-revision";folder.mkdir()
    shutil.copyfile(new_manifest,folder/"character.asset.json")
    runtime=new_manifest.parent/new_m["runtime"]["entry"]
    if sha(runtime)!=new_m["runtime"]["sha256"]:raise ValueError("Actual candidate runtime mismatch")
    shutil.copyfile(runtime,folder/new_m["runtime"]["entry"])
    print(out/source.name,"reviewed-character-revision/character.asset.json")
if __name__=="__main__":main(*[Path(x).resolve()for x in sys.argv[1:]])
