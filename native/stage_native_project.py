#!/usr/bin/env python3
"""Create a relocatable internal Fate Native engine/project validation bundle."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


class Closure:
    def __init__(self, root):
        self.root = root.resolve(strict=True)
        self.inputs = {}

    def add(self, file):
        # Preserve the same lexical path behavior as NativeProject's Resolve.
        logical = Path(os.path.abspath(file))
        try:
            relative = logical.relative_to(self.root)
        except ValueError:
            raise ValueError(f"Project dependency is outside the staging root: {file}") from None
        if logical.resolve(strict=True) != logical or not logical.is_file():
            raise ValueError(f"Expected ordinary, non-symlink Project file: {relative}")
        if relative not in self.inputs:
            self.inputs[relative] = digest(logical)
        return logical

    def ref(self, parent, relative):
        if not relative or Path(relative).is_absolute() or "\\" in relative:
            raise ValueError("Project reference must be a portable relative path")
        return self.add(parent.parent / relative)

    def read(self, file):
        return json.loads(self.add(file).read_text(encoding="utf-8"))

    def checked(self, parent, relative, checksum):
        path = self.ref(parent, relative)
        if self.inputs[path.relative_to(self.root)] != checksum:
            raise ValueError(f"Project dependency checksum mismatch: {path.name}")
        return path

    def asset(self, path):
        data = self.read(path)
        if data["dependencies"] or data["runtime"]["format"] != "glb":
            raise ValueError("Unresolved transitive asset or unsupported runtime asset format")
        if data["license"].get("redistribution") is False:
            raise ValueError("Asset explicitly disallows redistribution")
        target = data["runtime"]
        self.checked(path,target["entry"],target["sha256"])

    def motion(self, path, binding):
        self.checked(path,binding["path"],binding["sha256"])

    def collect(self, source):
        project = self.add(source)
        data = self.read(project)
        recipe = self.read(self.ref(project,data["recipe"]))
        lock = self.ref(project,data["brick_lockfile"])
        packages = self.read(lock)["packages"]
        selected = {step["brick"] for step in recipe["steps"]}
        found = set()
        for package in packages:
            kind = package["source"]
            uri = kind["uri"]
            if kind["type"] != "dir" or not uri.startswith("file://"):
                if package["package"] in selected:
                    raise ValueError("The selected Brick is not a local directory")
                continue
            directory = uri[7:]
            aliases = selected & {package["package"],Path(directory).name}
            if not aliases:
                continue
            if aliases & found:
                raise ValueError("Ambiguous selected Brick")
            found |= aliases
            marker = package["checksum"]
            if not marker.startswith("sha256:"):
                raise ValueError("Invalid Brick checksum kind")
            manifest = self.read(self.checked(lock, str(Path(directory)/"manifest.json"),marker[7:]))
            if manifest["dependencies"] or manifest.get("asset_dependencies"):
                raise ValueError("Unresolved transitive Brick dependencies")
        if found != selected:
            raise ValueError("A selected Recipe Brick is missing")
        self.asset(self.ref(project,data["asset_manifest"]))
        if data.get("anime_ramp_profile"):
            self.ref(project,data["anime_ramp_profile"])
        if "fidelity" in data:
            for binding in data["fidelity"]["presets"]:
                preset = self.checked(project,binding["path"],binding["sha256"])
                authored = self.read(preset)
                self.checked(preset,authored["ramp"],authored["ramp_sha256"])
        if "character" in data:
            actor = data["character"]
            self.asset(self.ref(project,actor["asset_manifest"]))
            if "motion" in actor:
                self.motion(project,actor["motion"])
            if "locomotion" in actor:
                for role in ("idle","move","air"):
                    self.motion(project,actor["locomotion"][role])
            if "material_profile" in actor:
                profile = self.checked(project,actor["material_profile"]["path"],actor["material_profile"]["sha256"])
                for slot in self.read(profile)["materials"].values():
                    if field := slot.get("face_field"):
                        self.checked(profile,field["png"],field["sha256"])
        return project.relative_to(self.root)


def stage(root, project, runtime, kernel, output, *, verify):
    deps = Closure(root)
    entry = deps.collect(project)
    if output.exists() or output.is_symlink():
        raise ValueError("A staging bundle must have a new destination")
    parent = output.parent.resolve(strict=True)
    metadata = {"format": 1, "project": (Path("project")/entry).as_posix(), "files": []}
    suffix = ".exe" if os.name == "nt" else ""
    with tempfile.TemporaryDirectory(prefix=".fate-stage-", dir=parent) as tmp:
        tmp = Path(tmp)
        for relative, expected in sorted(deps.inputs.items()):
            target = Path("project")/relative
            dest = tmp/target
            dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(deps.root/relative,dest)
            if digest(dest) != expected:
                raise ValueError(f"Input changed while staging: {relative}")
            metadata["files"].append({"path": target.as_posix(),"sha256": expected})
        for source, name in ((runtime,"fate_native_room"+suffix),(kernel,"fate_world_kernel"+suffix)):
            target = Path("bin")/name
            dest = tmp/target
            dest.parent.mkdir(parents=True,exist_ok=True)
            shutil.copyfile(source,dest)
            dest.chmod(0o755)
            metadata["files"].append({"path": target.as_posix(),"sha256": digest(dest)})
        (tmp/"bundle.json").write_text(json.dumps(metadata,sort_keys=True,indent=2)+"\n",encoding="utf-8")
        if verify:
            launch = subprocess.run([tmp/"bin"/("fate_native_room"+suffix),"--check-bundle"],
                                    cwd=tmp,check=False,timeout=30)
            if launch.returncode:
                raise ValueError("Relocated native runtime rejected the staged Project")
        output.mkdir(exist_ok=False)
        # The new output directory is reserved exclusively above. Publish
        # project first, then binaries, then the integrity receipt as the
        # completion marker. An interrupted publication won't look valid.
        for name in ("project","bin","bundle.json"):
            (tmp/name).rename(output/name)
    return metadata


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for key in ("root","project","runtime","kernel","output"):
        parser.add_argument(f"--{key}",type=Path,required=True)
    parser.add_argument("--verify",action="store_true",help="Run the relocated engine's --check-bundle gate")
    args = parser.parse_args()
    manifest = stage(args.root,args.project,args.runtime,args.kernel,args.output,verify=args.verify)
    print(f"Staged {len(manifest['files'])} verified entries; project={manifest['project']}")


if __name__ == "__main__":
    main()
