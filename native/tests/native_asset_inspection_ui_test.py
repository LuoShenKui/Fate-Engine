"""Actual SDL/Vulkan inspector UI on a private fresh unchanged Project clone."""
import json,shutil,subprocess,sys,tempfile
from pathlib import Path
from native_asset_inspection_test import tree,copy_asset,local

def main(binary,project,candidate):
    binary,project,candidate=(Path(x).resolve(strict=True)for x in (binary,project,candidate));old_before=tree(project.parent);new_before=tree(candidate.parent)
    primary=json.loads(project.read_bytes())['character']['asset_manifest'];bound=json.loads(local(project.parent,primary).read_bytes())['runtime']['sha256']
    candidate_rel=json.loads(candidate.read_bytes())['character']['asset_manifest'];unbound=json.loads(local(candidate.parent,candidate_rel).read_bytes())['runtime']['sha256'];assert bound!=unbound
    with tempfile.TemporaryDirectory(prefix='fate-asset-inspection-ui-') as tmp:
        staged=Path(tmp)/'project';shutil.copytree(project.parent,staged);copy_asset(candidate,staged/'unbound-review');before=tree(staged)
        p=subprocess.run([str(binary),str(staged/project.name),primary,'unbound-review/character.asset.json',bound,unbound],capture_output=True,text=True,timeout=240)
        print(p.stdout+p.stderr,end='');assert p.returncode==0,p.returncode
        assert tree(staged)==before,'Actual UI inspector modified clone inventory'
    assert tree(project.parent)==old_before and tree(candidate.parent)==new_before,'Original inputs changed'
if __name__=='__main__':main(*sys.argv[1:])
