#!/usr/bin/env python3
"""Prepare or install an explicitly authorized revision of an existing Fate SceneAsset."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import tempfile


def sha(data):
    return hashlib.sha256(data).hexdigest()


def ordinary(path):
    # A normal file at its declared location; this tool does not follow symlinks.
    resolved = path.resolve(strict=True)
    if path.absolute() != resolved or not stat.S_ISREG(path.stat().st_mode):
        raise ValueError(f"expected ordinary file: {path}")
    return resolved


def prepared(runtime, source, manifest, version, expected=None):
    source, manifest, runtime = map(ordinary, (source, manifest, runtime))
    base = manifest.read_bytes()
    old_digest = sha(base)
    if expected is not None and expected != old_digest:
        raise ValueError("manifest changed since preview")
    data = json.loads(base)
    asset, entry, license_info = data["asset"], data["runtime"], data["license"]
    if asset["type"] != "SceneAsset" or entry["format"] != "glb" or data["dependencies"]:
        raise ValueError("only existing self-contained Fate SceneAsset GLBs are supported")
    if data["compatibility"] != {"engine": ">=0.1.0", "fate_asset_protocol": ">=0.1 <0.2"}:
        raise ValueError("unsupported Fate SceneAsset protocol or engine declaration")
    if (not license_info["id"] or license_info.get("derivatives") is not True or
            license_info.get("redistribution") is not True or not data["provenance"]):
        raise ValueError("existing license or provenance does not authorize a distributable revision")
    if not re.fullmatch(r"(?:0|[1-9]\d*)\.(?:0|[1-9]\d*)\.(?:0|[1-9]\d*)", version):
        raise ValueError("use an explicit MAJOR.MINOR.PATCH revision")
    if not re.fullmatch(r"[0-9]+\.[0-9]+\.[0-9]+", asset["version"]):
        raise ValueError("template version is not a supported MAJOR.MINOR.PATCH")
    current = tuple(map(int, asset["version"].split(".")))
    new = tuple(map(int, version.split(".")))
    if new <= current:
        raise ValueError("new asset version must be higher than the installed version")
    original_entry = Path(entry["entry"])
    if original_entry.is_absolute() or ".." in original_entry.parts or "\\" in entry["entry"]:
        raise ValueError("existing SceneAsset entry must stay inside its manifest directory")
    with ordinary(manifest.parent/original_entry).open("rb") as stream:
        if hashlib.file_digest(stream,"sha256").hexdigest() != entry["sha256"]:
            raise ValueError("installed GLB does not match the existing manifest")
    # Bound a single immutable local capture so the validated/published bytes cannot diverge.
    cap = 256 * 1024 * 1024
    with source.open("rb") as stream:
        content = stream.read(cap+1)
    if not content or len(content) > cap:
        raise ValueError("GLB size must be between 1 byte and 256 MiB")
    digest = sha(content)
    if digest == entry["sha256"]:
        raise ValueError("unchanged GLB does not need a new revision")
    with tempfile.TemporaryDirectory(prefix="fate-scene-validate-") as work:
        snapshot = Path(work)/"source.glb"
        snapshot.write_bytes(content)
        check = subprocess.run([str(runtime), "--inspect-glb", str(snapshot)],
                               capture_output=True, text=True, timeout=30, check=False)
        if check.returncode:
            raise ValueError("original native importer rejected this GLB: " + check.stderr.strip())
    revisions = manifest.parent/"scene-revisions"
    target = revisions/(digest+".glb")
    asset["version"] = version
    entry["entry"], entry["sha256"] = str(target.relative_to(manifest.parent).as_posix()), digest
    receipt = {"asset": asset["id"], "version": version,
               "expected_manifest_sha256": old_digest, "input_sha256": digest,
               "entry": entry["entry"]}
    updated = (json.dumps(data, sort_keys=True, ensure_ascii=False, indent=2)+"\n").encode()
    return manifest, target, content, updated, receipt


def install(manifest, target, content, updated, receipt):
    # Cooperating authoring invocations serialize by manifest, and an external
    # edit detected before replacement causes a refusal rather than a lost edit.
    lock = manifest.with_name(manifest.name+".import-lock")
    lock.mkdir()
    try:
        if sha(ordinary(manifest).read_bytes()) != receipt["expected_manifest_sha256"]:
            raise ValueError("manifest changed since preview")
        revisions = target.parent
        revisions.mkdir(exist_ok=True)
        if revisions.resolve(strict=True) != revisions:
            raise ValueError("revision directory must not be a symlink")
        with tempfile.TemporaryDirectory(prefix=".fate-scene-install-", dir=manifest.parent) as staging:
            staging = Path(staging)
            new_payload = staging/"source.glb"
            new_manifest = staging/"manifest.json"
            new_payload.write_bytes(content)
            new_manifest.write_bytes(updated)
            os.chmod(new_manifest, stat.S_IMODE(manifest.stat().st_mode))
            try:
                os.link(new_payload, target)
            except FileExistsError:
                if sha(ordinary(target).read_bytes()) != receipt["input_sha256"]:
                    raise ValueError("existing immutable revision does not match the expected bytes")
            if sha(ordinary(manifest).read_bytes()) != receipt["expected_manifest_sha256"]:
                raise ValueError("manifest changed during import; no manifest was replaced")
            os.replace(new_manifest, manifest)
    finally:
        lock.rmdir()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    for name in ("runtime", "source", "manifest"):
        p.add_argument("--"+name, type=Path, required=True)
    p.add_argument("--version", required=True)
    p.add_argument("--expect-manifest")
    p.add_argument("--expect-input")
    args = p.parse_args()
    if (args.expect_manifest is None) != (args.expect_input is None):
        p.error("install requires both digest values returned by a preview")
    try:
        result = prepared(args.runtime, args.source, args.manifest, args.version, args.expect_manifest)
        receipt = result[-1]
        if args.expect_input:
            if args.expect_input != receipt["input_sha256"]:
                raise ValueError("input changed since preview")
            install(*result)
        print(json.dumps(receipt, sort_keys=True))
    except (KeyError, TypeError, ValueError, OSError, subprocess.TimeoutExpired) as exc:
        p.exit(1, f"Scene revision not installed: {exc}\n")


if __name__ == "__main__":
    main()
