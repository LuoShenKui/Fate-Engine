# SPDX-License-Identifier: MPL-2.0
"""Extend staged NPR host acceptance with a source-pinned CC0 character."""
import argparse
import csv
import importlib.util
import json
from pathlib import Path
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parent
spec = importlib.util.spec_from_file_location("accept", ROOT.parent / "npr_unity/accept.py")
host = importlib.util.module_from_spec(spec)
spec.loader.exec_module(host)


def prepare(blender, vrm, repo, ref, out):
    staged = host._stage_evidence(out)
    if host._git(repo, "rev-parse", "--verify", "--end-of-options", ref + "^{commit}").decode().strip() != staged["commit"]:
        raise ValueError("Character fixture and host must use the same commit.")
    patch = out / "project/Assets/FateNprCharacter"
    editor = out / "project/Assets/FateNprHostLabs/Editor/CaptureCharacter.cs"
    if patch.exists() or editor.exists():
        raise ValueError("Character stage already exists. Use a clean acceptance directory.")
    evidence = out / "evidence"
    log = evidence / "character.Blender.log"
    cmd = [str(blender), "-b", "-t", "2", "--python-exit-code", "1", "--python",
           str(ROOT / "convert_shino.py"), "--", str(vrm), str(patch)]
    with log.open("wb") as f:
        subprocess.run(cmd, check=True, stdout=f, stderr=subprocess.STDOUT, timeout=180)
    manifest = host._read(patch / "Slots.json")
    if manifest["fbxSha256"] != host._hash(patch / "ShinoFixture.fbx"):
        raise ValueError("Converted FBX digest differs from the verified export.")
    (patch / "indoor.json").write_bytes(host._git(repo, "show", f"{staged['commit']}:style/profiles/anime/lighting/indoor.json"))
    shutil.copy2(ROOT / "CaptureCharacter.cs", editor)
    receipt = {"commit": staged["commit"], "sourceSha256": manifest["sourceSha256"],
               "roundTrip": manifest["roundTrip"],
               "filesSha256": host._files_hashes(out / "project", list(patch.iterdir()) + [editor]),
               "status": "Blender round-trip verified; Unity capture not yet run"}
    host._write(evidence / "character.stage.json", receipt)
    print("Character fixture is staged in the isolated host only.")


OUTLINE_FILES = ("outline-character-off", "outline-character-on", "outline-control-off",
                 "outline-control-on", "outline-table-mask", "outline-difference-mask")


def require_outline_probe(data):
    probe = data.get("outlineProbe")
    if not isinstance(probe, dict):
        raise ValueError("No isolated character outline and depth evidence.")
    exposed, covered, leak = (probe.get(k) for k in
                              ("exposedSilhouettePixels", "coveredControlPixels", "leakedPixels"))
    if any(type(n) is not int for n in (exposed, covered, leak)) or not (
            16 <= exposed <= 1280 * 720 and 16 <= covered <= 1280 * 720 and leak == 0):
        raise ValueError("Missing silhouette, no proven foreground overlap, or outline leaked over the table.")
    return probe


def capture(editor, out, motion=False):
    evidence = out / "evidence"
    stage = host._stage_evidence(out)
    fixture = host._read(evidence / "character.stage.json")
    if fixture["commit"] != stage["commit"]:
        raise ValueError("Character stage does not match the tested host commit.")
    for local, expected in fixture["filesSha256"].items():
        if host._hash(out / "project" / local) != expected:
            raise ValueError(f"Character fixture changed: {local}")
    frames = evidence / "character"
    frames.mkdir()
    extra_args = ["-fateNprMotion"] if motion else []
    log = host._run(editor, out, "character", "-executeMethod", "FateNprCharacterCapture.Run",
                    "-fateNprCharacterOut", str(frames), *extra_args)
    report = frames / "character.json"
    data = host._read(report)
    if (data["unity"] != host.EDITOR or not data["api"] or data["api"] == "Null"
            or data["captured"] is not True or data["slots"] != 17 or data["skinnedParts"] != 3
            or len(data["changedPixels"]) != 3
            or not all(64 <= count <= 1280 * 720 * .65 for count in data["changedPixels"])):
        raise ValueError("Missing combined renderer, asset or localized A/B evidence.")
    outline_probe = require_outline_probe(data)
    images = []
    for i in range(3):
        names = [frames / f"character{i}-{s}.png" for s in ("off", "on")]
        if any(host._png_dimensions(n) != (1280, 720) for n in names) or host._hash(names[0]) == host._hash(names[1]):
            raise ValueError("Invalid A/B character images.")
        images.extend(names)
    extra = [frames / f"{name}.png" for name in OUTLINE_FILES]
    if any(host._png_dimensions(p) != (1280, 720) for p in extra):
        raise ValueError("Wrong isolated outline capture dimensions.")
    if host._hash(extra[0]) == host._hash(extra[1]) or host._hash(extra[2]) == host._hash(extra[3]):
        raise ValueError("Identical isolated outline captures cannot establish the probe.")
    images.extend(extra)
    if motion:
        sequence = frames / "motion"
        trace = sequence / "frames.csv"
        with trace.open(encoding="utf-8") as stream:
            rows = list(csv.DictReader(stream))
        if [int(row["frame"]) for row in rows] != list(range(48)):
            raise ValueError("Incomplete motion trace.")
        if len({(r["keyX"], r["keyY"], r["keyZ"]) for r in rows}) != 1:
            raise ValueError("Motion capture changed the world key.")
        if len({(r["cameraYaw"], r["distance"]) for r in rows[:22]}) != 1 or len({r["headYaw"] for r in rows[18:]}) != 1:
            raise ValueError("Head turn and camera travel overlapped.")
        sequence_files = [sequence / f"frame-{i:03d}.png" for i in range(48)]
        if any(host._png_dimensions(p) != (1280, 720) for p in sequence_files):
            raise ValueError("Unexpected motion frame dimensions.")
        if len({host._hash(sequence_files[i]) for i in (0, 9, 18, 33, 47)}) != 5:
            raise ValueError("Missing visible motion at sampled frames.")
        images.extend(sequence_files)
        images.append(trace)
    log_text = log.read_text(encoding="utf-8", errors="replace")
    if "Shader error" in log_text or "error CS" in log_text:
        raise ValueError("Compiler errors in character graphics log.")
    host._resolved(out)
    host._write(evidence / "character.summary.json", {
        "commit": stage["commit"], "framesSha256": host._files_hashes(frames, images + [report]),
        "editorLogSha256": host._hash(log), "functionalCapture": "passed", "outlineProbe": outline_probe,
        "visualReview": "blocked; requires review of masks, pose, clipping and material ordering"
    })


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=["stage", "capture", "run"])
    parser.add_argument("--motion", action="store_true", help="Capture a 48-frame head turn and camera pullback")
    parser.add_argument("--editor", type=Path)
    parser.add_argument("--blender", type=Path)
    parser.add_argument("--vrm", type=Path)
    parser.add_argument("--repo", type=Path, default=Path("."))
    parser.add_argument("--ref")
    parser.add_argument("--output", type=Path, required=True)
    ns = parser.parse_args()
    out = ns.output.resolve()
    try:
        if ns.action in ("capture", "run") and (ns.editor is None or not ns.editor.resolve().is_file()):
            raise ValueError("An actual Unity executable is required.")
        if ns.action in ("stage", "run") and not (ns.vrm and ns.blender and ns.ref):
            raise ValueError("--vrm, --blender and --ref are required to stage the character.")
        if ns.action == "run":
            host.stage(ns.repo.resolve(), ns.ref, out)
            host.edit_mode(ns.editor.resolve(), out)
            host.graphics(ns.editor.resolve(), out, "rendergraph")
        if ns.action in ("stage", "run"):
            prepare(ns.blender.resolve(), ns.vrm.resolve(), ns.repo.resolve(), ns.ref, out)
        if ns.action in ("capture", "run"):
            capture(ns.editor.resolve(), out, motion=ns.motion)
    except (ValueError, OSError, KeyError, ET.ParseError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Character fixture: {error}\n")


if __name__ == "__main__":
    main()
