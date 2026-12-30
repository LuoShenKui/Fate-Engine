"""Exercise the shipped entry point and exact player bytes after relocation."""
import hashlib
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

player, kernel, root = (Path(x).resolve() for x in sys.argv[1:4])
project = root / "native/fixtures/navigation.project.json"

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def invoke(args, expected, text, cwd=None):
    result = subprocess.run([str(x) for x in args], capture_output=True, text=True,
                            cwd=cwd, timeout=45)
    log = result.stdout + result.stderr
    if (result.returncode == 0) != expected or text not in log:
        raise RuntimeError(f"Unexpected player return {result.returncode}: {args}: {log}")
    print(text)

with tempfile.TemporaryDirectory(prefix="fate-player-boundary-") as name:
    temporary = Path(name)
    output = temporary / "capture must not exist"
    before = digest(project)
    for args in (
        ("--editor",), ("--edit-project", project), ("--smoke-editor-play", project),
        ("--capture-looks", project, output), ("--capture-look-motion", project, output),
        ("--capture-look-orbit", project, output), ("--capture-face-layers", project, output),
        ("--capture-head-360", project, output), ("--capture-npr-stages", project, output),
        ("--inspect-glb", root / "native/fixtures/navigation_ring.glb"),
        ("--view-glb", root / "native/fixtures/navigation_ring.glb"),
        ("--check-save", project, output),
    ):
        invoke([player, *args], False, "Fate player accepts signed Project or portable bundle")
    assert not output.exists() and digest(project) == before
    # No-project default launch must fail, not open a loose debug/test room.
    isolated = temporary / ("loose-player" + player.suffix)
    shutil.copy2(player, isolated)
    invoke([isolated], False, "No packaged project was found")
    invoke([player, "--check-project", project], True, "Fate Recipe")
    invoke([player, "--check-world", project], True, "Rust World Kernel verified")
    bundle = temporary / "bundle"
    invoke([sys.executable, "-I", root / "native/stage_native_project.py",
            "--root", root, "--project", project, "--runtime", player,
            "--kernel", kernel, "--output", bundle, "--verify"],
           True, "Fate bundle verified")
    relocated = bundle.rename(temporary / "relocated game")
    binary = relocated / "bin" / ("fate_native_room" + player.suffix)
    assert digest(binary) == digest(player)
    assert not (relocated / "bin" / "stage_native_project.py").exists()
    receipt = temporary / "receipt.json"
    invoke([binary, "--check-bundle", "--receipt", receipt], True, "Fate bundle verified")
    assert receipt.is_file()
    invoke([binary, "--editor"], False, "Fate player accepts signed Project or portable bundle")
    invoke([binary, "--edit-project", project], False, "Fate player accepts signed Project or portable bundle")
    assert digest(project) == before
    print(f"Exact player-only executable bytes survived canonical package rename: {digest(binary)}")
