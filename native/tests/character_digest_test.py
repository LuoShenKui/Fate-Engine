"""Check the native room rejects modified assets in a disposable Shino fixture."""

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
for name, diagnostic in (
    ("actor.vrm","Character GLB checksum mismatch"),
    ("shino_arm_motion_receipt.json","Character motion checksum mismatch"),
    ("shino_material_profile.json","Character material profile checksum mismatch"),
    ("shino_face_field_diagnostic.png","Face field image checksum mismatch"),
):
    path = project.parent/name
    before = path.read_bytes()
    try:
        path.write_bytes(before+b" ")
        check(1,diagnostic)
    finally:
        path.write_bytes(before)

check(0,"1 verified Brick")
print("Original Shino room: four changed asset inputs rejected at the digest gates; clean bytes reimported.")
