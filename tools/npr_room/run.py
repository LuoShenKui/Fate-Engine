"""Run the real character room with the optional profile bridge in a fresh Unity host."""
import argparse
import json
import os
from pathlib import Path
import shutil
import sys

root = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(root / "tools/npr_unity"))
import accept as host


def run(editor, out):
    host.stage(root, "HEAD", out)
    assets = out / "project/Assets"
    profiles = assets / "Resources/FateProfiles"
    profiles.mkdir(parents=True, exist_ok=True)
    shutil.copy(root / "style/profiles/anime/programmable-cel-v1.json", profiles)
    shutil.copy(Path(__file__).with_name("RoomFidelity.cs"), assets)
    shutil.copy(Path(__file__).with_name("RoomProbe.cs"), assets / "FateNprHostLabs/Editor")
    evidence = out / "evidence"
    host._write(evidence / "room-inputs.json", host._files_hashes(assets, assets.rglob("*")))
    host.edit_mode(editor, out)
    demo = assets / "FateDemo/Imports/CharacterFoundationDemo.unity-export.json"
    recipe = json.loads(demo.read_text(encoding="utf-8"))
    recipe["recipe"].setdefault("params", {})["fidelity_profile"] = {
        "schema_version": 1, "profile_id": "fate.anime.programmable-cel",
    }
    host._write(demo, recipe)
    shutil.copy(demo, evidence)
    settings = out / "project/ProjectSettings/ProjectSettings.asset"
    settings.write_text(settings.read_text().replace("m_ActiveColorSpace: 0", "m_ActiveColorSpace: 1"))
    old_out = os.environ.get("FATE_ROOM_OUT")
    os.environ["FATE_ROOM_OUT"] = str(evidence)
    try:
        log = host._run(editor, out, "room", "-executeMethod", "RoomProbe.Run")
    finally:
        if old_out is None:
            os.environ.pop("FATE_ROOM_OUT", None)
        else:
            os.environ["FATE_ROOM_OUT"] = old_out
    for name in ("recipe", "A", "B", "A2"):
        for suffix in ("", "-side"):
            if host._png_dimensions(evidence / f"{name}{suffix}.png") != (1280, 720):
                raise ValueError("Invalid capture dimensions")
    for suffix in ("", "-side"):
        def read(name):
            return (evidence / f"{name}{suffix}.png").read_bytes()
        if read("A") == read("B") or read("A") != read("A2") or read("recipe") != read("B"):
            raise ValueError("Unexpected profile or restoration pixels")
    trace = (evidence / "trace.txt").read_text()
    if trace.count("hit=1") != 2 or "drift=0" not in trace or "Shader error" in log.read_text():
        raise ValueError("Missing room evidence or shader errors")
    host._resolved(out)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("editor", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    run(args.editor.resolve(), args.output.resolve())
