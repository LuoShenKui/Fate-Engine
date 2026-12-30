"""Opt-in actual original artist draft -> reviewed native Move diagnostic."""
import copy
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()


def test(root,project,draft,cli,physical=None):
    receipt=draft/"motion-authoring-receipt.json";clip=draft/"candidate.motion.json"
    r=json.loads(receipt.read_text());original=json.loads(project.read_text())
    old=project.parent/original["character"]["locomotion"]["move"]["path"]
    before={p:sha(p) for p in (project,clip,receipt,old)}
    args=(str(project),str(clip),str(receipt),sha(receipt))
    def invoke(mode,*items,success=True):
        p=subprocess.run([str(cli),mode,*map(str,items)],capture_output=True,text=True,timeout=180)
        if success:
            assert p.returncode==0,p.stdout+p.stderr
            return json.loads(p.stdout)
        assert p.returncode!=0,p.stdout+p.stderr
        return p.stderr
    review=invoke("review",*args);out=root/"candidate"
    assert review["candidate_move_sha256"]==r["candidate_sha256"] and not review["automatic_signing"]
    done=invoke("apply",*args,review["review_sha256"],out)
    saved=out/done["project_filename"];new=json.loads(saved.read_text())
    new_link=new["character"]["locomotion"]["move"]
    assert sha(out/new_link["path"])==r["candidate_sha256"]==new_link["sha256"]
    new["character"]["locomotion"]["move"]=original["character"]["locomotion"]["move"]
    assert new==original and done["native_loader_verified"] and done["protected_leg_native_poses_exact"] and done["native_ozz_move_varies"]
    assert done["diagnostic_only"] and not done["physical_simulation_verified"] and not done["visual_accepted"]
    protected=sha(saved)
    assert "approval" in invoke("apply",*args,"0"*64,root/"bad-approval",success=False).lower()
    assert "receipt" in invoke("review",*args[:-1],"0"*64,success=False).lower()
    altered=root/"altered.motion.json";altered.write_bytes(clip.read_bytes()+b" ")
    assert "hash mismatch" in invoke("review",project,altered,receipt,sha(receipt),success=False).lower()
    assert "output" in invoke("apply",*args,review["review_sha256"],out,success=False).lower()
    # Even a recomputed artist candidate/receipt digest cannot bypass the
    # independent existing native protected-leg or baseline policy.
    for name,edit,reason in (
        ("protected",lambda c:next(t for t in c["tracks"] if t["node"]=="Fate_Foot.L")["rotation_xyzw"][1].__setitem__(slice(1,5),[0,0,0,1]),"protected"),
        ("duration",lambda c:c.__setitem__("duration_seconds",.75),"duration"),
        ("baseline",lambda c:c.clear(),"distinct")):
        bad=root/(name+".motion.json")
        c=json.loads(clip.read_text())
        if name=="baseline":bad.write_bytes(old.read_bytes())
        else:
            edit(c);bad.write_text(json.dumps(c))
        rr=copy.deepcopy(r);rr["candidate_sha256"]=sha(bad)
        rp=root/(name+"-receipt.json");rp.write_text(json.dumps(rr))
        assert reason in invoke("review",project,bad,rp,sha(rp),success=False).lower()
    assert all(sha(p)==h for p,h in before.items()) and sha(saved)==protected and not (root/"bad-approval").exists()
    print("Reviewed original Move, native Ozz protected-leg/world-pose sample and seven non-destructive negatives passed.")
    if physical:
        p=subprocess.run([str(physical),str(saved)],capture_output=True,text=True,timeout=240)
        # This is a separate functional gate, not asserted by staging.
        print(p.stdout.splitlines()[-1] if p.stdout else p.stderr)
        if p.returncode:raise RuntimeError("Original physical diagnostic rejected: "+p.stderr)


def main(project,draft,cli,physical=None):
    with tempfile.TemporaryDirectory(prefix="fate-reviewed-original-move-") as path:
        test(Path(path),Path(project).resolve(),Path(draft).resolve(),Path(cli).resolve(),
             Path(physical).resolve() if physical else None)

if __name__=="__main__":main(*sys.argv[1:])
