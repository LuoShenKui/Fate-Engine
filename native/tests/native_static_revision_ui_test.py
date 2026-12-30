"""Actual native UI on the same repo-owned fresh static geometry fixture."""
import subprocess,sys,tempfile
from pathlib import Path
from native_static_revision_test import stage,tree,sha

def main(binary,source):
    with tempfile.TemporaryDirectory(prefix='fate-reviewed-static-ui-')as td:
        root=Path(td);p,r=stage(root,Path(source));before=tree(root);candidate='candidate/navigation.asset.json'
        cmd=[str(Path(binary).resolve()),str(p),candidate,sha(root/candidate),sha(root/'candidate/navigation_ring.glb')]
        x=subprocess.run(cmd,capture_output=True,text=True,timeout=200);print(x.stdout+x.stderr,end='');assert x.returncode==0,x.returncode
        after=tree(root);assert before.keys()==after.keys() and {k for k in before if before[k]!=after[k]}=={r.name},'unexpected UI asset/project mutation'
if __name__=='__main__':main(*sys.argv[1:])
