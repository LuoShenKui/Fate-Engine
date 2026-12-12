"""Exercise missing dependencies in an idle disposable stage only."""
import argparse
from pathlib import Path
import shutil
from input_mac import require, run

if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("editor", type=Path)
    parser.add_argument("stage", type=Path)
    args = parser.parse_args()
    stage = args.stage.resolve()
    project = stage / "project"
    folder = stage / "evidence/guards"
    folder.mkdir()
    require(not (project / "Temp/UnityLockfile").exists(), "close Unity first")
    source = Path(__file__).with_name("RoomGuardCheck.cs")
    script = project / "Assets/FateNprHostLabs/Editor" / source.name
    meta = script.with_suffix(".cs.meta")
    require(not script.exists() and not meta.exists(), "stale check")
    moved = []
    try:
        for name in ("Lit.mat", "Lit.mat.meta"):
            path = project / "Assets/Resources" / name
            path.rename(folder / name)
            moved.append(path)
        shutil.copyfile(source, script)
        log = folder / "guard.log"
        run(folder, "guard", [str(args.editor.resolve()), "-batchmode", "-projectPath", str(project),
            "-executeMethod", "RoomGuardCheck.Run", "-quit", "-logFile", str(log)])
        require("Room guards OK" in log.read_text(), "incomplete dependency check")
    finally:
        script.unlink(missing_ok=True)
        meta.unlink(missing_ok=True)
        for path in moved:
            (folder / path.name).rename(path)
