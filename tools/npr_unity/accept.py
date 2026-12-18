# SPDX-License-Identifier: MPL-2.0
"""Stage the real Fate Unity host and run audited NPR acceptance checks."""
import argparse
from copy import deepcopy
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import tarfile
import xml.etree.ElementTree as ET
import zlib

ADAPTER = "adapters/unity/rendering/anime/Packages/com.fate.render.anime"
ID = "com.fate.render.anime"
URP = "com.unity.render-pipelines.universal"
TESTS = "com.unity.test-framework"
EDITOR = "6000.4.2f1"
CHANGESET = "7a4c1aeef971"
PACKAGES = {URP: "17.4.0", TESTS: "1.6.0"}
LABS = ("FaceLab", "CharacterDetailLab", "LightingLab", "OutlineLab")
PAIRS = {"face": (640, 360), "eye": (640, 360), "hair": (640, 360),
         "lighting": (640, 360), "outline720": (1280, 720), "outline1080": (1920, 1080)}
SAMPLE_TEST_CLASSES = {"DetailBindingTests", "FaceBindingTests", "LightingBindingTests",
                       "OutlineBindingTests", "RampBindingTests"}


def _write(path, data):
    path.write_text(json.dumps(data, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")


def _read(path):
    return json.loads(path.read_text(encoding="utf-8"))


def _hash(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def _files_hashes(root, paths):
    return {p.relative_to(root).as_posix(): _hash(p) for p in sorted(paths) if p.is_file()}


def _git(repo, *args):
    return subprocess.check_output(["git", "-C", str(repo), *args])


def stage(repo, ref, output):
    if output.exists():
        raise ValueError("Output must be a new directory.")
    head = _git(repo, "rev-parse", "--verify", "--end-of-options", ref + "^{commit}").decode().strip()
    archive = _git(repo, "archive", head, "unity", ADAPTER)
    output.mkdir(parents=True)
    try:
        tree = output / ".stage"
        tree.mkdir()
        with tarfile.open(fileobj=io.BytesIO(archive)) as t:
            t.extractall(tree, filter="data")
        base = tree / "unity"
        version = base / "ProjectSettings/ProjectVersion.txt"
        if version.read_text(encoding="utf-8").splitlines()[0] != "m_EditorVersion: " + EDITOR:
            raise ValueError("Host editor changed; re-evaluate the URP pin against its release notes.")
        version.write_text(f"m_EditorVersion: {EDITOR}\nm_EditorVersionWithRevision: {EDITOR} ({CHANGESET})\n", encoding="utf-8")
        embedded = base / "Packages" / ID
        shutil.copytree(tree / ADAPTER, embedded)
        package = embedded / "package.json"
        conf = _read(package)
        if conf.get("name") != ID or URP not in conf.get("dependencies", {}):
            raise ValueError("Unexpected adapter package contract.")
        original = deepcopy({k: conf.get(k) for k in ("version", "unity", "dependencies")})
        conf["unity"] = "6000.4"
        conf["dependencies"][URP] = PACKAGES[URP]
        _write(package, conf)
        manifest = base / "Packages/manifest.json"
        conf = _read(manifest)
        conf["dependencies"].update(PACKAGES)
        conf["testables"] = sorted(set(conf.get("testables", [])) | {ID})
        _write(manifest, conf)
        lab_root = base / "Assets/FateNprHostLabs"
        for lab in LABS:
            shutil.copytree(embedded / "Samples~" / lab, lab_root / lab)
        vendor = lab_root / "Editor"
        vendor.mkdir()
        shutil.copy2(Path(__file__).resolve().with_name("CaptureLabs.cs"), vendor / "CaptureLabs.cs")
        base.rename(output / "project")
        shutil.rmtree(tree)
        evidence = output / "evidence"
        evidence.mkdir()
        project = output / "project"
        _write(evidence / "staged.json", {
            "commit": head, "editor": EDITOR, "editorChangeset": CHANGESET, "packagesRequested": PACKAGES,
            "originalAdapter": original, "gitArchiveSha256": hashlib.sha256(archive).hexdigest(),
            "fixtureSha256": _files_hashes(project, (project / "Assets/FateNprHostLabs").rglob("*")),
            "adapterSha256": _files_hashes(project, (project / "Packages" / ID).rglob("*")),
            "status": "staged; Unity not run"
        })
        print(project)
    except Exception:
        shutil.rmtree(output)
        raise


def _stage_evidence(out):
    p = _read(out / "evidence/staged.json")
    project = out / "project"
    if p.get("editor") != EDITOR or p.get("packagesRequested") != PACKAGES:
        raise ValueError("Wrong staging version.")
    for entries in (p["adapterSha256"], p["fixtureSha256"]):
        for path, expected in entries.items():
            if _hash(project / path) != expected:
                raise ValueError(f"Staged input changed: {path}")
    return p


def _run(editor, out, mode, *args):
    if not editor.is_file() or not os.access(editor, os.X_OK):
        raise ValueError("Unity executable is not available at that path.")
    evidence = out / "evidence"
    record = evidence / f"{mode}.command.json"
    log = evidence / f"{mode}.Editor.log"
    if record.exists() or log.exists():
        raise ValueError(f"{mode} was already attempted; use a fresh stage to avoid stale evidence.")
    command = [str(editor), "-batchmode", "-accept-apiupdate", "-projectPath", str(out / "project"), "-logFile", str(log), *args]
    _write(record, {"argv": command, "exit": None})
    try:
        result = subprocess.run(command, timeout=900, check=False)
    except subprocess.TimeoutExpired as exc:
        _write(record, {"argv": command, "exit": "timeout"})
        raise ValueError(f"Unity timed out; see {log}.") from exc
    _write(record, {"argv": command, "exit": result.returncode})
    if result.returncode or not log.is_file() or not log.stat().st_size:
        raise ValueError(f"Unity failed (exit {result.returncode}) or omitted its Editor log: {log}")
    return log


def _resolved(out):
    p = out / "project/Packages/packages-lock.json"
    lock = _read(p)["dependencies"]
    for package, pin in PACKAGES.items():
        if lock.get(package, {}).get("version") != pin:
            raise ValueError(f"Unity did not resolve {package} at {pin}.")
    if lock.get(ID, {}).get("source") != "embedded":
        raise ValueError("Unity did not resolve the staged adapter as embedded.")
    shutil.copy2(p, out / "evidence/packages-lock.json")


def enforce_edit_mode(report):
    root = ET.parse(report).getroot()
    namespaces = "Fate.Rendering.Anime.Tests."
    adapter = [c for c in root.findall(".//test-case")
               if namespaces in (c.get("fullname", "") + " " + c.get("classname", ""))]
    classes = {c.get("classname", "").split(".")[-1] for c in adapter}
    if (root.get("result") != "Passed" or not SAMPLE_TEST_CLASSES <= classes
            or any(c.get("result") != "Passed" for c in adapter)):
        raise ValueError("Edit Mode evidence is absent, incomplete, failed, or skipped.")
    return len(adapter)


def edit_mode(editor, out):
    p = _stage_evidence(out)
    evidence = out / "evidence"
    report = evidence / "editmode.xml"
    if report.exists():
        raise ValueError("Stale Edit Mode XML; use a fresh stage.")
    log = _run(editor, out, "edit-mode", "-nographics", "-runTests", "-testPlatform", "EditMode",
               "-testResults", str(report))
    # TestRunner controls the exit; -quit would terminate before tests finish.
    if EDITOR not in log.read_text(encoding="utf-8", errors="replace"):
        raise ValueError("Editor log does not identify the pinned Unity version.")
    total = enforce_edit_mode(report)
    _resolved(out)
    _write(evidence / "edit-mode.summary.json", {
        "commit": p["commit"], "adapterTests": total, "editMode": "passed",
        "graphics": "not evaluated by Edit Mode", "visualReview": "blocked",
        "xmlSha256": _hash(report), "editorLogSha256": _hash(log),
        "packagesLockSha256": _hash(evidence / "packages-lock.json")
    })
    print(f"Edit Mode passed ({total} adapter tests); not a graphics or visual pass.")


def _png_dimensions(path):
    png = path.read_bytes()
    if png[:16] != b"\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR":
        raise ValueError(f"Capture lacks a valid PNG header: {path}")
    size = struct.unpack(">II", png[16:24])
    pos, image_bytes = 8, 0
    while pos + 12 <= len(png):
        n = struct.unpack_from(">I", png, pos)[0]
        end = pos + 8 + n
        if end + 4 > len(png) or struct.unpack_from(">I", png, end)[0] != zlib.crc32(png[pos + 4:end]):
            raise ValueError(f"Capture has an incomplete or corrupt PNG chunk: {path}")
        kind = png[pos + 4:pos + 8]
        if kind == b"IDAT":
            image_bytes += n
        if kind == b"IEND" and not n and image_bytes and end + 4 == len(png):
            return size
        pos = end + 4
    raise ValueError(f"Capture omits PNG image data or its final chunk: {path}")


def enforce_graphics(evidence, mode, report):
    root = _read(report)
    if (root.get("unityVersion") != EDITOR or root.get("mode") != mode
            or not root.get("api") or root.get("api") == "Null"
            or root.get("complete") is not True):
        raise ValueError("Incomplete, mismatched or graphics-disabled capture.")
    pairs = root.get("pairs", [])
    if len(pairs) != len(PAIRS) or {p["id"] for p in pairs} != set(PAIRS):
        raise ValueError("Capture did not cover all required probe comparisons.")
    captures = []
    for p in pairs:
        w, h = PAIRS[p["id"]]
        if (p["width"], p["height"]) != (w, h):
            raise ValueError(f"Wrong size for {p['id']}")
        if not 16 <= p["changedPixels"] < w * h or p["repeatDeltaPixels"] != 0:
            raise ValueError(f"Expected a stable, localized A/B difference: {p['id']}")
        for suffix in ("off", "on"):
            file = evidence / f"{p['id']}-{suffix}.png"
            if _png_dimensions(file) != (w, h):
                raise ValueError(f"Wrong PNG size: {file}")
            captures.append(file)
        if _hash(captures[-2]) == _hash(captures[-1]):
            raise ValueError(f"A/B files are identical: {p['id']}")
    return captures


def graphics(editor, out, mode):
    p = _stage_evidence(out)
    evidence = out / "evidence"
    captures = evidence / mode
    captures.mkdir()
    report = captures / "captures.json"
    log = _run(editor, out, mode, "-executeMethod", "FateNprHostCapture.Run",
               "-fateNprOut", str(captures), "-fateNprPipeline", mode)
    files = enforce_graphics(captures, mode, report)
    log_text = log.read_text(encoding="utf-8", errors="replace")
    if "Shader error" in log_text or "error CS" in log_text:
        raise ValueError("Capture log logged shader or C# compiler errors.")
    _resolved(out)
    _write(evidence / f"{mode}.summary.json", {
        "commit": p["commit"], "mode": mode, "functionalCapture": "passed",
        "visualReview": "blocked; captures require V01–V10 assessment",
        "captureSha256": _files_hashes(captures, files + [report]),
        "editorLogSha256": _hash(log), "packagesLockSha256": _hash(evidence / "packages-lock.json")
    })
    print(f"{mode} deterministic A/B captures passed; do not mark visual acceptance without review.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    sub = parser.add_subparsers(dest="command", required=True)
    s = sub.add_parser("stage")
    s.add_argument("repo", type=Path)
    s.add_argument("ref")
    s.add_argument("output", type=Path)
    for name in ("edit-mode", "graphics", "run"):
        p = sub.add_parser(name)
        p.add_argument("editor", type=Path)
        p.add_argument("output", type=Path)
        if name != "edit-mode":
            p.add_argument("--mode", choices=["rendergraph"], default="rendergraph")
        if name == "run":
            p.add_argument("--repo", type=Path, required=True)
            p.add_argument("--ref", required=True)
    opt = parser.parse_args()
    try:
        if opt.command == "stage":
            stage(opt.repo.resolve(), opt.ref, opt.output.resolve())
        else:
            editor, output = opt.editor.resolve(), opt.output.resolve()
            if opt.command == "run":
                stage(opt.repo.resolve(), opt.ref, output)
                edit_mode(editor, output)
            if opt.command == "edit-mode":
                edit_mode(editor, output)
            else:
                graphics(editor, output, opt.mode)
    except (ValueError, OSError, subprocess.CalledProcessError, ET.ParseError, KeyError) as exc:
        parser.exit(1, f"{opt.command}: {exc}\n")


if __name__ == "__main__":
    main()
