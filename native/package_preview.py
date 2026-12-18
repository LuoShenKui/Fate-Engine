#!/usr/bin/env python3
"""Stage, sign, and archive a local macOS Fate Native Room preview."""

import argparse
import hashlib
import json
import platform
import plistlib
import re
import shutil
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def output(*command: str) -> str:
    return subprocess.check_output(command, cwd=ROOT, text=True).strip()


def run(*command: str) -> None:
    subprocess.run(command, cwd=ROOT, check=True)


def copy_rust_notices(destination: Path) -> None:
    metadata = json.loads(output(
        "cargo", "metadata", "--locked", "--offline", "--format-version", "1",
        "--manifest-path", str(ROOT / "runtime/door_core/Cargo.toml"),
    ))
    notices = []
    for package in metadata["packages"]:
        if package["source"] is None:
            continue
        name = f"{package['name']}-{package['version']}"
        directory = Path(package["manifest_path"]).parent
        files = sorted(file for file in directory.iterdir() if file.is_file() and
                       file.name.upper().startswith(("LICENSE", "COPYING", "NOTICE")))
        if not files:
            raise RuntimeError(f"missing license text for {name}")
        target = destination / "Rust" / name
        target.mkdir(parents=True)
        for file in files:
            shutil.copyfile(file, target / file.name)
        notices.append({"crate": name, "license": package["license"], "source": package["source"]})
    (destination / "rust-crates.json").write_text(json.dumps(notices, indent=2) + "\n")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, required=True)
    parser.add_argument("--output-dir", type=Path, required=True)
    parser.add_argument("--cmake", default="cmake")
    args = parser.parse_args()
    if platform.system() != "Darwin":
        parser.error("the native preview packaging target requires macOS")

    build = args.build_dir.resolve()
    stage = args.output_dir.resolve()
    app = stage / "Fate Native Room.app"
    if stage.exists() and any(stage.iterdir()):
        parser.error("output directory must be empty")
    stage.mkdir(parents=True, exist_ok=True)
    run(args.cmake, "--build", str(build), "--config", "Release", "--target", "fate_native_room")
    run(args.cmake, "--install", str(build), "--config", "Release", "--prefix", str(stage),
        "--component", "native_preview")

    contents = app / "Contents"
    paths = [contents / "MacOS" / name for name in ("fate_native_room", "fate_world_kernel")]
    architectures = [output("lipo", "-archs", str(path)) for path in paths]
    if architectures[0] != architectures[1]:
        raise RuntimeError(f"preview executables have different architectures: {architectures}")
    arch = architectures[0].replace(" ", "-")
    versions = [value for path in paths for value in re.findall(r"^\s*minos\s+([\d.]+)",
                output("otool", "-l", str(path)), re.MULTILINE)]
    minimum = max(versions, key=lambda value: tuple(map(int, value.split("."))))

    info = contents / "Info.plist"
    with info.open("rb") as stream:
        plist = plistlib.load(stream)
    plist["LSMinimumSystemVersion"] = minimum
    with info.open("wb") as stream:
        plistlib.dump(plist, stream)

    resources = contents / "Resources"
    copy_rust_notices(resources / "Licenses")
    manifest = {
        "architecture": architectures[0],
        "minimum_macos": minimum,
        "source_commit": output("git", "rev-parse", "HEAD"),
        "contains_worktree_changes": bool(output("git", "status", "--short")),
        "signing": "ad-hoc",
    }
    (resources / "preview-build.json").write_text(json.dumps(manifest, indent=2) + "\n")
    run("codesign", "--force", "--sign", "-", str(paths[1]))
    run("codesign", "--force", "--sign", "-", str(app))
    run("codesign", "--verify", "--deep", "--strict", str(app))

    zip_path = stage / f"FateNativeRoom-macos-{arch}-preview.zip"
    run("ditto", "-c", "-k", "--keepParent", str(app), str(zip_path))
    with zip_path.open("rb") as stream:
        digest = hashlib.file_digest(stream, "sha256").hexdigest()
    zip_path.with_suffix(".zip.sha256").write_text(f"{digest}  {zip_path.name}\n")
    print(zip_path)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
