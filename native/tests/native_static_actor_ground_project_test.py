"""Run explicit static peer ground QA on a disposable copy of a signed Project."""
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile


def main():
    executable = Path(sys.argv[1]).resolve(strict=True)
    project = Path(sys.argv[2]).resolve(strict=True)
    ui = len(sys.argv) == 4 and sys.argv[3] == "--ui"
    before = project.read_bytes()
    with tempfile.TemporaryDirectory(prefix="fate-static-actor-ground-") as folder:
        copy = Path(folder) / "project"
        shutil.copytree(project.parent, copy)
        descriptor = copy / project.name
        files = lambda: {str(p.relative_to(copy)): hashlib.sha256(p.read_bytes()).hexdigest()
                         for p in copy.rglob("*") if p.is_file()}
        baseline = files()
        subprocess.run([str(executable), str(descriptor)] +
                       (["--scene-character-ground-snap-ui"] if ui else []),
                       check=True, timeout=150)
        if descriptor.read_bytes() != before or files() != baseline:
            raise RuntimeError("ground QA did not restore exact copied scene closure")
    if project.read_bytes() != before:
        raise RuntimeError("original signed fixture changed")


if __name__ == "__main__":
    main()
