"""Run only on a disposable, prepared --playable stage. No packages required."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import xml.etree.ElementTree as ET
import zlib


def require(condition, message):
    if not condition:
        raise RuntimeError(message)


def png(path):
    # Unity ReadPixels is bottom-up RGB24. Preserve every sample.
    data = path.read_bytes()
    w, h = 1280, 720
    stride = w * 3
    require(len(data) == stride*h, str(path))
    rows = b"".join(b"\0" + data[i:i+stride] for i in range(stride*(h-1), -1, -stride))

    def chunk(tag, body):
        return struct.pack(">I", len(body)) + tag + body + struct.pack(">I", zlib.crc32(tag+body))

    path.with_suffix(".png").write_bytes(
        b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
        + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
    return data


def run(folder, name, command, **env):
    result = subprocess.run(command, env={**os.environ, **env}, timeout=900 if name == "build" else 60)
    (folder / (name+".json")).write_text(json.dumps(dict(argv=command, env=env, exit=result.returncode), indent=2))
    require(result.returncode == 0, name)


def verify(folder, mode):
    log = (folder / (mode+".log")).read_text()
    require("Initializing Metal" in log and "Exception:" not in log and "Shader error" not in log, mode)
    cel = "fate.anime.programmable-cel@0.1.0"
    views = dict(re.findall(r"^View (\w+) (.+)$", log, re.M))
    require(views["cel"] == views["control"] == views["restored"], "portrait drift")
    require(views["recipe"] == views["start"] and len({views["recipe"], views["cel"], views["overview"]}) == 3, "camera cycle")
    samples = dict(re.findall(r"^Sample (\w+) 1280x720 (.+)$", log, re.M))
    frames = {}
    for name in ("recipe", "cel", "control", "restored", "overview", "start", "near", "pickup"):
        line = samples[name]
        standard = name == "control" or (mode == "standard" and name in ("start", "near", "pickup"))
        require(line.startswith("profile=" + ("standard" if standard else cel) + " "), name)
        a, p = map(json.loads, re.search(r"actor=(.*) prop=(.*) heldMatch", line).groups())
        held = name == "pickup"
        require(a["HasProp"] == p["IsHeld"] == int(held) and f"heldMatch={held} skins=3" in line, name)
        for axis in ("x", "z"):
            require((a["Position"][axis] > 1.5) == (name in ("near", "pickup")), name)
        frames[name] = png(folder / f"{mode}-{name}.rgb")
    require(frames["cel"] == frames["restored"], "cel restoration")
    # Exclude the top HUD. An image difference does not certify artistic quality.
    a, b = frames["cel"], frames["control"]
    changed = sum(a[i:i+3] != b[i:i+3] for i in range(0, 1280*600*3, 3))
    require(changed > 0, "identical portrait")
    return dict(portrait=views["cel"], changed=changed, samples=samples)


def main(editor, stage):
    tools = Path(__file__).resolve().parent
    project = stage / "project"
    evidence = stage / "evidence"
    folder = evidence / "input"
    folder.mkdir()
    require(json.loads((evidence / "prepare.command.json").read_text())["exit"] == 0, "prepare")
    tests = ET.parse(evidence / "editmode.xml").getroot()
    require(tests.get("result") == "Passed" and int(tests.get("passed")) >= 18, "Edit Mode")
    target = project / "Assets/RoomInputCheck.cs"
    meta = target.with_suffix(".cs.meta")
    require(not target.exists() and not meta.exists(), "stale tester")
    for source in ("RoomControls.cs", "RoomFidelity.cs", "RoomActorVisual.cs", "FateNprHostLabs/Editor/PrepareRoom.cs"):
        require((project / "Assets" / source).read_bytes() == (tools.parent / Path(source).name).read_bytes(), source)
    app = folder / "Check.app"
    files = [tools / "RoomInputCheck.cs", Path(__file__), *tools.parent.glob("*.cs"), tools.parent / "run.py"]
    hashes = {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in files}
    (folder / "sources.json").write_text(json.dumps(hashes, indent=2))
    try:
        shutil.copyfile(tools / "RoomInputCheck.cs", target)
        run(folder, "build", [str(editor), "-batchmode", "-projectPath", str(project),
            "-executeMethod", "PrepareRoom.BuildMac", "-quit", "-logFile", str(folder / "build.log")],
            FATE_MAC_APP=str(app))
    finally:
        target.unlink(missing_ok=True)
        meta.unlink(missing_ok=True)
    exe, = (app / "Contents/MacOS").iterdir()
    for mode in ("cel", "standard"):
        run(folder, mode, [str(exe), "-screen-width", "1280", "-screen-height", "720",
            "-screen-fullscreen", "0", "-logFile", str(folder / (mode+".log"))], ROOM_TEST=str(folder / mode))
    results = {mode: verify(folder, mode) for mode in ("cel", "standard")}
    (folder / "results.json").write_text(json.dumps(results, indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("editor", type=Path)
    parser.add_argument("stage", type=Path)
    args = parser.parse_args()
    main(args.editor.resolve(), args.stage.resolve())
