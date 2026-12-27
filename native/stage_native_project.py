#!/usr/bin/env python3
"""Create a relocatable internal Fate Native engine/project validation bundle."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


class Closure:
    def __init__(self, root, *, owner_internal_original=False):
        self.owner_internal_original = owner_internal_original
        self.root = root.resolve(strict=True)
        self.inputs = {}
        self.project_recipe = None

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
        logical = self.add(file)
        raw = logical.read_bytes()
        if hashlib.sha256(raw).hexdigest() != self.inputs[logical.relative_to(self.root)]:
            raise ValueError(f"Input changed while reading: {logical.name}")
        return json.loads(raw.decode("utf-8"))

    def checked(self, parent, relative, checksum):
        path = self.ref(parent, relative)
        if self.inputs[path.relative_to(self.root)] != checksum:
            raise ValueError(f"Project dependency checksum mismatch: {path.name}")
        return path

    def asset(self, path, *, character=False):
        data = self.read(path)
        if data["dependencies"] or data["runtime"]["format"] != "glb":
            raise ValueError("Unresolved transitive asset or unsupported runtime asset format")
        if data["license"].get("redistribution") is False:
            # Private owner-only verification is not permission to redistribute
            # restricted assets. Only a Fate-native cooked, project-owned
            # original character can be included with this explicit mode.
            license = data["license"]
            asset = data.get("asset", {})
            provenance = data.get("provenance", {})
            permitted = (self.owner_internal_original and character
                         and asset.get("type") == "CharacterAsset"
                         and asset.get("id", "").startswith("fate.character.original.cooked.")
                         and license.get("id") == "Fate-Internal-Original"
                         and license.get("attribution") == "project-owner"
                         and license.get("commercial_use") is True and license.get("derivatives") is True
                         and provenance.get("author") == "Fate Engine project, original generated source authored for this project"
                         and provenance.get("source", "").startswith("Fate native identity cooker; source GLB "))
            if not permitted:
                raise ValueError("Asset explicitly disallows redistribution")
        target = data["runtime"]
        return self.checked(path,target["entry"],target["sha256"]), target["sha256"]

    def motion(self, path, binding):
        self.checked(path,binding["path"],binding["sha256"])

    def collect(self, source):
        project = self.add(source)
        data = self.read(project)
        self.project_recipe = self.ref(project,data["recipe"]).relative_to(self.root)
        recipe = self.read(self.root / self.project_recipe)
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
        for instance in recipe.get("static_instances", []):
            manifest = self.ref(project, instance["asset_manifest"])
            if not manifest.is_relative_to(project.parent):
                raise ValueError("A static asset manifest is outside the Project")
            payload, revision = self.asset(manifest)
            if revision != instance["runtime_sha256"]:
                raise ValueError(f"Static placement revision mismatch: {instance['id']}")
            if not payload.is_relative_to(project.parent):
                raise ValueError("A static asset payload is outside the Project")
        if data.get("anime_ramp_profile"):
            self.ref(project,data["anime_ramp_profile"])
        if "fidelity" in data:
            for binding in data["fidelity"]["presets"]:
                preset = self.checked(project,binding["path"],binding["sha256"])
                authored = self.read(preset)
                self.checked(preset,authored["ramp"],authored["ramp_sha256"])
        actors = [data["character"]] if "character" in data else []
        if "additional_actors" in data:
            additional = data["additional_actors"]
            if not actors or not isinstance(additional,list) or len(additional)!=1:
                raise ValueError("Additional actors require one supported scene instance and a primary character")
            for entry in additional:
                if not isinstance(entry,dict) or set(entry)-{"id","character","yaw_degrees","support_sole_material"} or not {"id","character"}<=set(entry) or not isinstance(entry["character"],dict):
                    raise ValueError("Additional actor requires id and character binding")
                ident=entry["id"]
                if not isinstance(ident,str) or not 1<=len(ident)<=64 or ident=="primary" or any(
                    c not in "abcdefghijklmnopqrstuvwxyz0123456789-_" for c in ident):
                    raise ValueError("Invalid additional actor identity")
                yaw=entry.get("yaw_degrees",0)
                if isinstance(yaw,bool) or not isinstance(yaw,(int,float)) or not math.isfinite(yaw) or not -180<=yaw<=180:
                    raise ValueError("Additional actor yaw outside [-180,180]")
                actor=entry["character"]
                if (set(actor)-{"asset_manifest","position_meters","binding","material_profile","identity_profile","motion","route_goal_meters","locomotion",
                                   "presentation_pose_hz","secondary_spring_roots","secondary_spring_root_motion_scale",
                                   "secondary_spring_bend_preference_degrees","facial_presentation","original_iris_palette","original_hair_palette","original_skin_palette"}
                    or actor.get("binding","scene")!="scene"):
                    raise ValueError("Unsupported additional actor binding")
                # The selector identifies a material inside the signed character
                # GLB, not a filesystem reference. Preserve its value, reject
                # unsupported/orphan selectors, and let native verification
                # resolve the actual signed heel/toe geometry.
                if "support_sole_material" in entry:
                    selector=entry["support_sole_material"]
                    loc=actor.get("locomotion",{})
                    if not isinstance(selector,str) or not 1<=len(selector)<=256:
                        raise ValueError("Invalid routed support sole material")
                    if "route_goal_meters" not in actor or not isinstance(loc,dict) or "walk_support" not in loc or "walk_cycle_meters" not in loc:
                        raise ValueError("Routed support sole material requires authored routed walk support and stride")
                elif isinstance(actor.get("locomotion"),dict) and "walk_support" in actor["locomotion"]:
                    raise ValueError("Routed walk support requires signed sole material")
                actors.append(actor)
        for actor in actors:
            _, actor_sha = self.asset(self.ref(project,actor["asset_manifest"]),character=True)
            if "identity_profile" in actor:
                link=actor["identity_profile"]
                if not isinstance(link,dict) or set(link)!={"path","sha256"}:
                    raise ValueError("Invalid signed character identity link")
                identity=self.checked(project,link["path"],link["sha256"])
                authored=self.read(identity)
                if authored.get("asset_sha256")!=actor_sha:
                    raise ValueError("Character identity profile must bind the exact actor GLB")
            if "motion" in actor:
                self.motion(project,actor["motion"])
            if "locomotion" in actor:
                for role in ("idle","move","air"):
                    self.motion(project,actor["locomotion"][role])
                loc=actor["locomotion"]
                if "turn_positive" in loc or "turn_negative" in loc:
                    if actor.get("binding")!="player" or "locomotion_turn_drive" not in actor or not {"turn_positive","turn_negative"}<=set(loc):
                        raise ValueError("Turn step requires player turn drive and both signed directional clips")
                    for role in ("turn_positive","turn_negative"):
                        self.motion(project,loc[role])
            if "sprint" in actor and "motion" in actor["sprint"]:
                self.motion(project,actor["sprint"]["motion"])
            if "material_profile" in actor:
                profile = self.checked(project,actor["material_profile"]["path"],actor["material_profile"]["sha256"])
                for slot in self.read(profile)["materials"].values():
                    if field := slot.get("face_field"):
                        self.checked(profile,field["png"],field["sha256"])
                    if ink := slot.get("internal_ink_distance"):
                        self.checked(profile,ink["png"],ink["sha256"])
        return project.relative_to(self.root)


def stage(root, project, runtime, kernel, output, *, verify, expected_project=None, expected_recipe=None, owner_internal_original=False):
    deps = Closure(root,owner_internal_original=owner_internal_original)
    entry = deps.collect(project)
    if expected_project is not None and deps.inputs[entry] != expected_project:
        raise ValueError("Project changed on disk. Reload it before exporting.")
    if expected_recipe is not None and deps.inputs[deps.project_recipe] != expected_recipe:
        raise ValueError("Recipe changed on disk. Reload it before exporting.")
    if output.exists() or output.is_symlink():
        raise ValueError("A staging bundle must have a new destination")
    parent = output.parent.resolve(strict=True)
    metadata = {"format": 1, "project": (Path("project")/entry).as_posix(), "files": []}
    if owner_internal_original:
        metadata["purpose"] = "private-owner-validation-not-for-redistribution"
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
    parser.add_argument("--expected-project-sha256", help="Reject changed Project bytes for an editor session")
    parser.add_argument("--expected-recipe-sha256", help="Reject changed Recipe bytes for an editor session")
    parser.add_argument("--owner-internal-original",action="store_true",help="Private owner-only validation of Fate-cooked original characters; never permits redistribution")
    args = parser.parse_args()
    try:
        manifest = stage(args.root,args.project,args.runtime,args.kernel,args.output,verify=args.verify,
                         expected_project=args.expected_project_sha256, expected_recipe=args.expected_recipe_sha256,
                         owner_internal_original=args.owner_internal_original)
    except (OSError, ValueError, KeyError, subprocess.TimeoutExpired) as error:
        parser.exit(1, f"Export failed: {error}\n")
    print(f"Staged {len(manifest['files'])} verified entries; project={manifest['project']}")


if __name__ == "__main__":
    main()
