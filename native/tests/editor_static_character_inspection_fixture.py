#!/usr/bin/env python3
"""Real typed static source and ordinary edit-session controller CPU gates."""
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from native_static_character_inspection_capture import glb, sha

def inventory(root):
    return {str(p.relative_to(root)):(hashlib.sha256(p.read_bytes()).hexdigest(),p.stat().st_mtime_ns)
            for p in root.rglob("*") if p.is_file() and not p.is_symlink()}

def main(repo,exe,mode=None):
    with tempfile.TemporaryDirectory(prefix="fate-static-inspection-controller-") as tmp:
        base=Path(tmp).resolve()
        ordinary=base/"ordinary"
        files=("native/fixtures/navigation.project.json","native/fixtures/navigation.recipe.json",
               "native/fixtures/navigation.brick.lock.json","native/fixtures/navigation.asset.json",
               "native/fixtures/navigation_ring.glb","systems/brick/packages/door/manifest.json",
               "style/profiles/anime/programmable-cel-v1.json")
        for name in files:
            target=ordinary/name
            target.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(repo/name,target)
        source=base/"static.glb"
        source.write_bytes(glb(True))
        link=base/"linked.glb"
        link.symlink_to(source)
        before=inventory(base)
        assert mode in (None,"on","off")
        result=subprocess.run([str(exe),str(ordinary/files[0]),str(source),sha(source.read_bytes()),str(link) if mode is None else mode],
                              capture_output=True,text=True,timeout=40 if mode is None else 120)
        assert result.returncode==0,(result.stdout,result.stderr)
        assert inventory(base)==before and link.is_symlink() and link.resolve()==source
        print(result.stdout,end="")

if __name__=="__main__":
    assert len(sys.argv) in (3,4)
    main(*(Path(p).resolve() for p in sys.argv[1:3]),mode=sys.argv[3] if len(sys.argv)==4 else None)
