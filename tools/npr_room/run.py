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


def run(editor, out, shino_stage=None, playable=False):
    if playable and not shino_stage:
        raise ValueError('--playable requires --shino-stage')
    host.stage(root, "HEAD", out)
    assets = out / "project/Assets"
    shutil.copy(Path(__file__).with_name("RoomActorVisual.cs"), assets)
    if shino_stage:
        receipt = host._read(shino_stage / "evidence/character.stage.json")
        source = shino_stage / "project/Assets/FateNprCharacter"
        dest = assets / "Resources/FateShino"
        dest.mkdir(parents=True)
        manifest = host._read(source / "Slots.json")
        if manifest["license"] != "CC0-1.0" or manifest["sourceSha256"] != "7768b02572aa596de48382c86f8bff0cd1320ab07a2c0df20d254eceff0f39b3":
            raise ValueError("Unexpected character source")
        for name in ["Slots.json", "ShinoFixture.fbx", *(s["texture"] for s in manifest["slots"])]:
            if Path(name).name != name or host._hash(source / name) != receipt["filesSha256"]["Assets/FateNprCharacter/" + name]:
                raise ValueError("Invalid staged asset " + name)
            shutil.copyfile(source / name, dest / name)
        shutil.copy(source / "Slots.json", out / "evidence")
    profiles = assets / "Resources/FateProfiles"
    profiles.mkdir(parents=True, exist_ok=True)
    shutil.copy(root / "style/profiles/anime/programmable-cel-v1.json", profiles)
    shutil.copy(Path(__file__).with_name("RoomFidelity.cs"), assets)
    if not playable:
        shutil.copy(Path(__file__).with_name("RoomProbe.cs"), assets / "FateNprHostLabs/Editor")
    else:
        shutil.copy(Path(__file__).with_name("RoomControls.cs"), assets)
        shutil.copy(Path(__file__).with_name("PrepareRoom.cs"), assets / "FateNprHostLabs/Editor")
        shutil.copy(Path(__file__).with_name("PLAY.md"), out / "project")
    evidence = out / "evidence"
    host._write(evidence / "room-inputs.json", host._files_hashes(assets, assets.rglob("*")))
    host.edit_mode(editor, out)
    demo = assets / "FateDemo/Imports/CharacterFoundationDemo.unity-export.json"
    recipe = json.loads(demo.read_text(encoding="utf-8"))
    recipe["recipe"].setdefault("params", {})["fidelity_profile"] = {
        "schema_version": 1, "profile_id": "fate.anime.programmable-cel",
    }
    if shino_stage:
        recipe["recipe"]["params"]["actor_visual_id"] = "fate.cc0.shino.v1"
    host._write(demo, recipe)
    shutil.copy(demo, evidence)
    settings = out / "project/ProjectSettings/ProjectSettings.asset"
    settings.write_text(settings.read_text().replace("m_ActiveColorSpace: 0", "m_ActiveColorSpace: 1"))
    if playable:
        host._write(evidence / "play-inputs.json", host._files_hashes(assets, assets.rglob("*")))
        host._run(editor, out, "prepare", "-executeMethod", "PrepareRoom.Setup", "-quit")
        print("Open project, then Fate > Play Shino Room")
        return
    old_out = os.environ.get("FATE_ROOM_OUT")
    os.environ["FATE_ROOM_OUT"] = str(evidence)
    try:
        log = host._run(editor, out, "room", "-executeMethod", "RoomProbe.Run")
    finally:
        if old_out is None:
            os.environ.pop("FATE_ROOM_OUT", None)
        else:
            os.environ["FATE_ROOM_OUT"] = old_out
    views = ("", "-side", "-actor") if shino_stage else ("", "-side")
    for name in ("recipe", "A", "B", "A2"):
        for suffix in views:
            if host._png_dimensions(evidence / f"{name}{suffix}.png") != (1280, 720):
                raise ValueError("Invalid capture dimensions")
    for suffix in views:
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
    parser.add_argument("--shino-stage", type=Path, help="Prior verified CC0 character stage")
    parser.add_argument("--playable", action="store_true", help="Prepare an interactive Shino room instead of a capture run")
    args = parser.parse_args()
    run(args.editor.resolve(), args.output.resolve(), args.shino_stage, args.playable)
