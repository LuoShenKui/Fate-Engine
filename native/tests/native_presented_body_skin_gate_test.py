"""Actual editor-only native 168-tick runtime plus strict presented-body BVH."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import shutil


def main():
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("runtime","blender","audit","project"):
        p.add_argument(name,type=Path)
    p.add_argument("--player",type=Path,help="prove shipping binary does not expose the QA path")
    p.add_argument("--output",type=Path,help="fresh private proof directory")
    a=p.parse_args()
    temp=Path(tempfile.mkdtemp(prefix="fate-presented-body-")) if not a.output else None
    root=a.output.resolve() if a.output else temp/"proof"
    root.mkdir()
    # A failing real geometry gate is valuable evidence, not a disposable
    # test setup. Retain private failure proof and announce its location.
    print(f"Private presented-body QA evidence directory: {root}",flush=True)
    runtime=a.runtime.resolve(strict=True)
    project=a.project.resolve(strict=True)
    # No ambient unrelated smoke modes may silently change this frame schedule.
    env={k:v for k,v in os.environ.items() if not k.startswith("FATE_NATIVE_SMOKE_") and
         k not in ("FATE_NATIVE_QA_PRESENTED_BODY","FATE_NATIVE_FRAME_COST_TRACE")}
    env.update(FATE_NATIVE_RENDERER="vulkan",LP_NUM_THREADS="1",FATE_NATIVE_SMOKE_SOLE_TRACE="1",
               FATE_NATIVE_SMOKE_SOLE_MATERIAL="Fate_BaseBody_Neutral",
               FATE_NATIVE_SMOKE_STREET_CAMERA="orbit-near",FATE_NATIVE_QA_PRESENTED_BODY=str(root/"capture"))
    cmd=[str(runtime),"--smoke-project-headless",str(project)]
    # Existing path must fail closed. It may not replace anything in the output.
    existing=root/"existing"; existing.mkdir(); sentinel=existing/"sentinel"; sentinel.write_text("untouched")
    duplicate_env=dict(env,FATE_NATIVE_QA_PRESENTED_BODY=str(existing))
    with (root/"existing.log").open("wb") as log:
        rejected=subprocess.run(cmd,cwd=runtime.parent,env=duplicate_env,stdout=log,stderr=subprocess.STDOUT,timeout=90)
    assert rejected.returncode!=0 and list(existing.iterdir())==[sentinel] and sentinel.read_text()=="untouched"
    assert b"capture directory must be new" in (root/"existing.log").read_bytes()
    # The old omitted-material configuration must still refuse rather than
    # silently skip the real native sole/support fixture or fake a pose.
    missing_material=root/"missing-sole-material"
    missing_env=dict(env,FATE_NATIVE_QA_PRESENTED_BODY=str(missing_material))
    missing_env.pop("FATE_NATIVE_SMOKE_SOLE_MATERIAL")
    with (root/"missing-sole-material.log").open("wb") as log:
        denied=subprocess.run(cmd,cwd=runtime.parent,env=missing_env,stdout=log,stderr=subprocess.STDOUT,timeout=90)
    assert denied.returncode!=0 and not (missing_material/"snapshot.json").exists()
    assert b"Sole trace needs a bound player, locomotion, and distinct heel/toe mesh support." in (root/"missing-sole-material.log").read_bytes()
    with (root/"runtime.log").open("wb") as log:
        subprocess.run(cmd,cwd=runtime.parent,env=env,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=420)
    snapshot=root/"capture"/"snapshot.json"
    d=json.loads(snapshot.read_text())
    assert d["project_sha256"]==hashlib.sha256(project.read_bytes()).hexdigest()
    assert b"Fate Native Room GPU bootstrap exited cleanly." in (root/"runtime.log").read_bytes()
    if a.player:
        player=a.player.resolve(strict=True)
        player_env=dict(env,FATE_NATIVE_QA_PRESENTED_BODY=str(root/"shipping-must-not-capture"))
        # Player honors its preexisting smoke options but never creates QA output.
        with (root/"player.log").open("wb") as log:
            subprocess.run([str(player),"--smoke-project-headless",str(project)],cwd=player.parent,
                           env=player_env,stdout=log,stderr=subprocess.STDOUT,check=True,timeout=420)
        assert not (root/"shipping-must-not-capture").exists()
    command=[str(a.blender.resolve(strict=True)),"-b","--factory-startup","-noaudio","-t","1","--python-exit-code","2",
             "--python",str(a.audit.resolve(strict=True)),"--","--presented",str(snapshot),str(root/"receipt.json")]
    # Dropping a selected sample cannot make an existing defect disappear.
    missing=root/"missing-sample.json"
    incomplete=dict(d,samples=d["samples"][:-1])
    missing.write_text(json.dumps(incomplete))
    rejected_proof=root/"missing-sample-receipt.json"
    with (root/"missing-sample.log").open("wb") as log:
        rejected=subprocess.run([*command[:-2],str(missing),str(rejected_proof)],stdout=log,stderr=subprocess.STDOUT,timeout=30)
    assert rejected.returncode!=0 and not rejected_proof.exists()
    assert b"missing or rearranged start/move/stop samples" in (root/"missing-sample.log").read_bytes()
    missing.unlink()
    subprocess.run(command,check=True,timeout=240)
    receipt=json.loads((root/"receipt.json").read_text())
    assert receipt["whole_body_diagnostic"]["absolute_defect_free"] and receipt["artist_approved"] is False
    print("Actual final presented native body geometry PASS; this is not artistic approval.")
    if temp is not None:shutil.rmtree(temp)


if __name__=="__main__":
    main()
