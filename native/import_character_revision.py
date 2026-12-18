#!/usr/bin/env python3
"""Preview and install a verified revision of an existing Fate Native character."""
import argparse
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from import_scene_revision import install, ordinary, sha
from stage_native_project import Closure, digest


def canonical(data):
    return (json.dumps(data, ensure_ascii=False, sort_keys=True, indent=2)+"\n").encode()


def closure_digest(closure):
    return sha(canonical({path.as_posix():value for path,value in closure.inputs.items()}))


def prepare(root, project, runtime, source, version, expected=None):
    runtime, source = map(ordinary, (runtime,source))
    closure = Closure(root)
    entry = closure.collect(project)
    source_project = closure.root/entry
    project_data = closure.read(source_project)
    manifest = closure.ref(source_project,project_data["character"]["asset_manifest"])
    if manifest == closure.ref(source_project,project_data["asset_manifest"]):
        raise ValueError("character and scene cannot share a revision manifest")
    base = manifest.read_bytes()
    old_manifest = closure.inputs[manifest.relative_to(closure.root)]
    if sha(base)!=old_manifest:
        raise ValueError("character manifest changed during validation")
    data = json.loads(base)
    asset, original, rights = data["asset"],data["runtime"],data["license"]
    if asset.get("type")!="CharacterAsset" or original["format"]!="glb" or data["dependencies"]:
        raise ValueError("expected an existing self-contained CharacterAsset")
    if rights.get("derivatives") is not True or rights.get("redistribution") is not True or not data["provenance"]:
        raise ValueError("existing license and provenance must permit a distributable revision")
    token=r"(?:0|[1-9]\d*)\.(?:0|[1-9]\d*)\.(?:0|[1-9]\d*)"
    if not re.fullmatch(token,version) or not re.fullmatch(token,asset["version"]):
        raise ValueError("use explicit MAJOR.MINOR.PATCH versions")
    if tuple(map(int,version.split(".")))<=tuple(map(int,asset["version"].split("."))):
        raise ValueError("new asset version must be higher than installed")
    cap=256*1024*1024
    with source.open("rb") as stream:
        payload=stream.read(cap+1)
    if not payload or len(payload)>cap:
        raise ValueError("character size must be between 1 byte and 256 MiB")
    revision=sha(payload)
    if revision==original["sha256"]:
        raise ValueError("unchanged character does not need a new revision")
    dest=manifest.parent/"character-revisions"/(revision+".glb")
    asset["version"]=version
    original["entry"]=dest.relative_to(manifest.parent).as_posix()
    original["sha256"]=revision
    updated=canonical(data)
    receipt={"asset":asset["id"],"version":version,"entry":original["entry"],
             "expected_manifest_sha256":old_manifest,"input_sha256":revision,
             "expected_project_closure_sha256":closure_digest(closure)}
    if expected is not None and any(receipt[k]!=value for k,value in expected.items()):
        raise ValueError("preview no longer matches the project, character manifest, or source")
    # Validate both original and replacement on the same copied, independently
    # verified closure. No changes to the attached project before preflight.
    with tempfile.TemporaryDirectory(prefix="fate-character-preflight-") as tmp:
        staged=Path(tmp)
        for relative, checksum in closure.inputs.items():
            copy=staged/relative
            copy.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(ordinary(closure.root/relative),copy)
            if digest(copy)!=checksum:
                raise ValueError(f"input changed while staging: {relative}")
        def check(which):
            result=subprocess.run([str(runtime),"--check-project",str(staged/entry)],capture_output=True,
                                  text=True,timeout=30,check=False)
            if result.returncode:
                raise ValueError(f"native runtime rejected {which} character project: {result.stderr.strip()}")
        check("installed")
        new_file=staged/dest.relative_to(closure.root)
        new_file.parent.mkdir(parents=True,exist_ok=True)
        new_file.write_bytes(payload)
        (staged/manifest.relative_to(closure.root)).write_bytes(updated)
        check("replacement")
    return closure,manifest,dest,payload,updated,receipt


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    for key in ("root","project","runtime","source"):
        parser.add_argument("--"+key,type=Path,required=True)
    parser.add_argument("--version",required=True)
    parser.add_argument("--expect-manifest")
    parser.add_argument("--expect-input")
    parser.add_argument("--expect-project")
    args=parser.parse_args()
    values=(args.expect_manifest,args.expect_input,args.expect_project)
    if any(values) and not all(values):
        parser.error("install requires all three preview digests")
    try:
        expected=(dict(zip(("expected_manifest_sha256","input_sha256","expected_project_closure_sha256"),values))
                  if all(values) else None)
        closure,*result=prepare(args.root,args.project,args.runtime,args.source,args.version,expected)
        if expected is not None:
            current=Closure(closure.root)
            current.collect(args.project)
            if closure_digest(current)!=expected["expected_project_closure_sha256"]:
                raise ValueError("project changed during preflight")
            install(*result)
        print(json.dumps(result[-1],sort_keys=True))
    except (KeyError,TypeError,ValueError,OSError,subprocess.TimeoutExpired) as exc:
        parser.exit(1,f"Character revision not installed: {exc}\n")


if __name__=="__main__":
    main()
