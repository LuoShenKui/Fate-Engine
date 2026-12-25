#!/usr/bin/env python3
"""Pinned signed actor route transaction on original native nav fixture."""
import copy
import hashlib
import json
from pathlib import Path
import subprocess
import sys
runtime,source,author=map(Path,sys.argv[1:4])
before=source.read_bytes()
doc=json.loads(before)
main=doc["character"]
motion=main["motion"]
second={k:copy.deepcopy(main[k]) for k in ("asset_manifest","material_profile") if k in main}
second.update(binding="scene",position_meters=[1.5,0,.9],route_goal_meters=[6.5,0,.9],
              locomotion={"move_speed_mps":1.8,"blend_seconds":.15,**{k:copy.deepcopy(motion) for k in ("idle","move","air")}})
doc["additional_actors"]=[{"id":"npc_route","yaw_degrees":90,"character":second}]
fixture=source.parent/"signed-routed-actor.project.json"
fixture.write_text(json.dumps(doc,indent=2)+"\n")
def hashes():
    return {str(p.relative_to(source.parent)):hashlib.sha256(p.read_bytes()).hexdigest()
            for p in source.parent.rglob("*") if p.is_file() and p!=fixture}
assets=hashes()
subprocess.run([str(runtime),"--check-project",str(fixture)],check=True,timeout=30)
subprocess.run([str(author),str(fixture)],check=True,timeout=90)
assert hashes()==assets and source.read_bytes()==before
print("Signed routed actor transaction leaves every other fixture file byte exact.")

# Explicit signed surface support uses the original project and route editor,
# not an independent asset pipeline. The route transaction must preserve the
# support window, material selector and original signed dependencies.
routed=copy.deepcopy(doc)
actor=routed["additional_actors"][0]
actor["support_sole_material"]="F00_001_01_Shoes_01_CLOTH"
c=actor["character"]
c["presentation_pose_hz"]=24
c["locomotion"]["walk_cycle_meters"]=1.4
c["locomotion"]["walk_support"]={
    side:{"nodes":[f"J_Bip_{letter}_{n}" for n in ("UpperLeg","LowerLeg","Foot")],
          "phase":phase,"max_correction_m":.06,"max_planted_slip_mps":.06,"max_support_edge_slip_mps":.24}
    for side,letter,phase in (("left","L",[.02,.48,.02]),("right","R",[.52,.98,.02]))}
fixture=source.parent/"signed-routed-support.project.json"
fixture.write_text(json.dumps(routed,indent=2)+"\n")
assets=hashes()
subprocess.run([str(runtime),"--check-project",str(fixture)],check=True,timeout=30)
subprocess.run([str(author),str(fixture)],check=True,timeout=90)
assert hashes()==assets and json.loads(fixture.read_bytes())["additional_actors"][0]["support_sole_material"]==actor["support_sole_material"]
for name,mutate,expected in (
    ("missing",lambda a:a.pop("support_sole_material"),"Walk support expects"),
    ("wrong",lambda a:a.update(support_sole_material="unsigned-material"),"cannot identify distinct signed heel/toe"),
    ("orphan",lambda a:a["character"]["locomotion"].pop("walk_support"),"requires authored walk support")):
    invalid=copy.deepcopy(routed);mutate(invalid["additional_actors"][0])
    bad=source.parent/f"signed-routed-support-{name}.project.json"
    bad.write_text(json.dumps(invalid,indent=2)+"\n")
    r=subprocess.run([str(runtime),"--check-project",str(bad)],capture_output=True,text=True,timeout=30)
    assert r.returncode!=0 and expected in r.stdout+r.stderr,(name,r.stdout,r.stderr)
    bad.unlink()
print("Signed routed support parser and route edit cold reopen / restoration preserve selector and every signed dependency; invalid configurations rejected.")
