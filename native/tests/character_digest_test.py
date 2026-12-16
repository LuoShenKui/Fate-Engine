"""Check the native room rejects modified assets in a disposable Shino fixture."""

import json
from pathlib import Path
import subprocess
import sys

runtime, project_file = sys.argv[1:]
project = Path(project_file)


def launch():
    return subprocess.run([runtime,"--check-project",str(project)],
                          text=True,capture_output=True,timeout=30)


def check(returncode, text):
    run = launch()
    if run.returncode != returncode or text not in run.stdout + run.stderr:
        raise AssertionError(run.stdout + run.stderr)


check(0,"1 verified Brick")
targets = [(project.parent/name, diagnostic) for name, diagnostic in (
    ("actor.vrm","Character GLB checksum mismatch"),
    ("shino_arm_motion_receipt.json","Character motion checksum mismatch"),
    ("shino_material_profile.json","Character material profile checksum mismatch"),
    ("shino_face_field_diagnostic.png","Face field image checksum mismatch"),
)]
authored = json.loads(project.read_text(encoding="utf-8"))
if authored.get("fidelity"):
    preset = project.parent/authored["fidelity"]["presets"][0]["path"]
    ramp = preset.parent/json.loads(preset.read_text(encoding="utf-8"))["ramp"]
    targets.extend(((preset,"Fidelity preset checksum mismatch"),(ramp,"Fidelity ramp checksum mismatch")))
targets.append((project.parent/"../../systems/brick/packages/door/manifest.json","Brick manifest checksum mismatch"))
for path, diagnostic in targets:
    before = path.read_bytes()
    try:
        path.write_bytes(before+b" ")
        check(1,diagnostic)
    finally:
        path.write_bytes(before)

check(0,"1 verified Brick")
print(f"Original Shino room: {len(targets)} changed asset inputs rejected at the digest gates; clean bytes reimported.")
