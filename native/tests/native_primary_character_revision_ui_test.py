"""Clone explicit owner-private original assets; actual Vulkan/SDL test."""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def digest(p):
    with p.open("rb") as f:
        return hashlib.file_digest(f,"sha256").hexdigest()


def tree(root):
    out={}
    for p in root.rglob("*"):
        if p.is_symlink():
            raise ValueError("private fixture cannot contain symlinks")
        if p.is_file():
            out[str(p.relative_to(root))]=digest(p)
    return out


def local(root, path):
    p=Path(path)
    if p.is_absolute() or ".." in p.parts or "\\" in path:
        raise ValueError("nonlocal signed asset")
    q=(root/p).resolve(strict=True)
    if not q.is_relative_to(root) or not q.is_file():
        raise ValueError("invalid signed asset path")
    return q


def main(binary, old, new):
    binary,old,new=(Path(x).resolve(strict=True) for x in (binary,old,new))
    old_tree=tree(old.parent);new_tree=tree(new.parent)
    old_doc=json.loads(old.read_text())
    old_manifest=local(old.parent,old_doc["character"]["asset_manifest"])
    new_manifest=local(new.parent,json.loads(new.read_text())["character"]["asset_manifest"])
    m=json.loads(new_manifest.read_text());old_m=json.loads(old_manifest.read_text())
    if old_m["runtime"]["sha256"]==m["runtime"]["sha256"]:
        raise ValueError("expected genuinely different prepared original asset")
    payload=local(new_manifest.parent,m["runtime"]["entry"])
    expected_sha=digest(payload)
    if expected_sha!=m["runtime"]["sha256"]:
        raise ValueError("candidate runtime hash differs")
    with tempfile.TemporaryDirectory(prefix="fate-primary-revision-ui-") as tmp:
        root=Path(tmp)/"staged";shutil.copytree(old.parent,root)
        project=root/old.name
        folder=root/"ui-reviewed-character";folder.mkdir()
        candidate=folder/"character.asset.json";shutil.copyfile(new_manifest,candidate)
        staged_payload=folder/m["runtime"]["entry"];staged_payload.parent.mkdir(parents=True,exist_ok=True)
        shutil.copyfile(payload,staged_payload)
        before=tree(root)
        manifest=str(candidate.relative_to(root))
        result=subprocess.run([str(binary),str(project),manifest,digest(candidate),expected_sha],check=False,
                              capture_output=True,text=True,timeout=240)
        print(result.stdout+result.stderr,end="")
        if result.returncode:
            raise RuntimeError(f"actual UI failed: {result.returncode}")
        expected=json.loads(old.read_text())
        expected["character"]["asset_manifest"]=manifest
        if json.loads(project.read_text())!=expected:
            raise ValueError("final Project differs outside reviewed primary link")
        after=tree(root)
        before.pop(old.name);after.pop(old.name)
        if before!=after:
            raise ValueError("unrelated cloned project dependency changed")
    if tree(old.parent)!=old_tree or tree(new.parent)!=new_tree:
        raise ValueError("private source input mutated")


if __name__=="__main__":
    main(*sys.argv[1:])
