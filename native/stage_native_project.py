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


class _Pairs(dict):
    def __init__(self, pairs):
        super().__init__(pairs)
        self.pairs = pairs


def _values(obj, key):
    return [value for k, value in obj.pairs if k == key] if isinstance(obj, _Pairs) else []


def _audio_recipe(raw):
    recipe = json.loads(raw, object_pairs_hook=_Pairs)
    steps_values = _values(recipe, "steps")
    has_audio = False
    for steps in steps_values:
        if not isinstance(steps, list):
            continue
        for step in steps:
            slots_values = _values(step, "slot_bindings")
            has_step_audio = False
            for slots in slots_values:
                audio_values = _values(slots, "audio.open_close")
                if not audio_values:
                    continue
                has_audio = has_step_audio = True
                if len(audio_values) != 1:
                    raise ValueError("Duplicate Door audio Recipe binding key")
                binding = audio_values[0]
                if isinstance(binding, _Pairs) and len(binding.pairs) != len(binding):
                    raise ValueError("Duplicate Door audio Recipe binding key")
            if has_step_audio and any(len(_values(step, k)) > 1 for k in ("brick", "instance_id", "slot_bindings")):
                raise ValueError("Duplicate Door audio Recipe binding key")
    if has_audio and len(steps_values) != 1:
        raise ValueError("Duplicate Door audio Recipe binding key")
    return recipe


def _strict_audio_manifest(raw):
    def unique(pairs):
        out = dict(pairs)
        if len(out) != len(pairs):
            raise ValueError("Duplicate Door AudioAsset manifest key")
        return out
    return json.loads(raw, object_pairs_hook=unique)


def _scene_feature_count(value):
    if isinstance(value,_Pairs):
        return sum((k=="scene_feature_motion")+_scene_feature_count(v) for k,v in value.pairs)
    if isinstance(value,dict):
        return sum((k=="scene_feature_motion")+_scene_feature_count(v) for k,v in value.items())
    if isinstance(value,list):return sum(_scene_feature_count(v) for v in value)
    return 0

def _strict_feature_json(raw):
    def unique(pairs):
        data=dict(pairs)
        if len(data)!=len(pairs):raise ValueError("Scene feature duplicate JSON member")
        return data
    return json.loads(raw,object_pairs_hook=unique)

def _feature_keys(spec,keys):
    if not isinstance(spec,dict) or set(spec)!=set(keys):
        raise ValueError("Scene feature exact object shape required")

def _feature_digest(value):
    return isinstance(value,str) and len(value)==64 and all(c in "0123456789abcdef" for c in value)

def _feature_portable(value):
    return (isinstance(value,str) and 0<len(value)<=1024 and
        not any(c in value for c in '\\:"<>|?*') and not any(ord(c)<32 or ord(c)==127 for c in value) and
        all(x not in ("",".","..") for x in value.split("/")))

def collect_scene_feature_dependencies(project,expected_sha):
    """Value-only feature binding closure discovery. Not native/renderer validation
    or staging authority; normal Closure.collect still refuses the field.
    Trusted quiescent local source only, no copy/publish."""
    project=Path(project)
    if not project.is_absolute() or project.resolve(strict=True)!=project or not project.is_file() or not _feature_digest(expected_sha):
        raise ValueError("Scene feature requires canonical Project and explicit digest")
    pins={}
    def pinned(path,sha,cap):
        if not _feature_digest(sha) or path.resolve(strict=True)!=path or not path.is_file() or not path.is_relative_to(project.parent):
            raise ValueError("Scene feature requires canonical Project-local pinned file")
        size=path.stat().st_size
        if not 0<size<=cap:raise ValueError("Scene feature file budget")
        with path.open("rb") as stream:raw=stream.read(cap+1)
        if len(raw)!=size or path.stat().st_size!=size or hashlib.sha256(raw).hexdigest()!=sha:
            raise ValueError("Scene feature file checksum mismatch")
        return raw
    def take(parent,link,cap):
        _feature_keys(link,("path","sha256"))
        if not _feature_portable(link["path"]):raise ValueError("Invalid scene feature portable reference")
        path=parent.parent/link["path"]
        name=path.relative_to(project.parent).as_posix()
        if name in pins:raise ValueError("Scene feature dependency alias refused")
        raw=pinned(path,link["sha256"],cap)
        pins[name]=link["sha256"]
        return path,raw
    raw=pinned(project,expected_sha,1024*1024);doc=_strict_feature_json(raw)
    if doc.get("version")!=1 or type(doc.get("version")) is not int or _scene_feature_count(doc)!=1 or not isinstance(doc.get("additional_actors"),list) or len(doc["additional_actors"])!=1 or "character" not in doc:
        raise ValueError("Scene feature requires exact ordinary V1 additional actor")
    entry=doc["additional_actors"][0]
    if not isinstance(entry,dict) or set(entry)-{"id","character","yaw_degrees"} or not {"id","character"}<=set(entry):
        raise ValueError("Scene feature additional actor fields")
    actor=entry["character"]
    _feature_keys(actor,("asset_manifest","asset_manifest_sha256","binding","position_meters","material_profile","scene_feature_motion"))
    if actor["binding"]!="scene":raise ValueError("Scene feature stationary scene binding required")
    spec=actor["scene_feature_motion"]
    _feature_keys(spec,("version","rig_semantics","features"))
    if type(spec["version"]) is not int or spec["version"]!=1 or not isinstance(spec["features"],list) or not 1<=len(spec["features"])<=3:
        raise ValueError("Scene feature bounded authored clip list")
    manifest,mraw=take(project,{"path":actor["asset_manifest"],"sha256":actor["asset_manifest_sha256"]},1024*1024)
    m=_strict_feature_json(mraw);runtime=m["runtime"]
    if runtime["format"]!="glb" or m["dependencies"] or "camera_morph_guard" in m:
        raise ValueError("Unsupported scene feature asset metadata")
    take(manifest,{"path":runtime["entry"],"sha256":runtime["sha256"]},128*1024*1024)
    _,mat=take(project,actor["material_profile"],8*1024*1024)
    mat=_strict_feature_json(mat);_feature_keys(mat,("version","materials"))
    if type(mat["version"]) is not int or mat["version"]!=1 or not isinstance(mat["materials"],dict) or any(s!={"semantic":"Generic"} for s in mat["materials"].values()):
        raise ValueError("Scene feature generic material required")
    wrapper,wraw=take(project,spec["rig_semantics"],64*1024)
    w=_strict_feature_json(wraw);_feature_keys(w,("version","asset_sha256","plan"))
    if type(w["version"]) is not int or w["version"]!=1 or w["asset_sha256"]!=runtime["sha256"]:
        raise ValueError("Scene feature semantic wrapper identity mismatch")
    take(wrapper,w["plan"],1024*1024)
    groups=set();motions=set()
    for row in spec["features"]:
        _feature_keys(row,("group","motion","rate","initial_seconds"))
        group=row["group"]
        if not isinstance(group,str) or not 0<len(group)<=128 or group in groups:
            raise ValueError("Scene feature distinct groups required")
        groups.add(group)
        _,mraw=take(project,row["motion"],64*1024*1024)
        h=row["motion"]["sha256"]
        if h in motions:raise ValueError("Scene feature duplicate motion digest")
        motions.add(h)
        motion=_strict_feature_json(mraw);_feature_keys(motion,("version","duration_seconds","tracks"))
        if type(motion["version"]) is not int or motion["version"]!=1 or not isinstance(motion["tracks"],list) or not motion["tracks"]:
            raise ValueError("Scene feature exact authored precision clip")
        for t in motion["tracks"]:_feature_keys(t,("node","rotation_xyzw"))
        rate,initial,duration=row["rate"],row["initial_seconds"],motion["duration_seconds"]
        if any(type(n) not in (int,float) or not math.isfinite(n) for n in (rate,initial,duration)) or not (0<=rate<=4 and 0<=initial<=duration and 0<duration<=120):
            raise ValueError("Scene feature clock outside bounded duration/rate")
    for name,sha in pins.items():pinned(project.parent/name,sha,128*1024*1024)
    if pinned(project,expected_sha,1024*1024)!=raw:raise ValueError("Scene feature Project changed")
    return dict(sorted(pins.items()))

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

    def door_audio(self, project, binding):
        # Strict new slot: cap and capture bytes before any generic unbounded
        # hash/read; keep exactly the same observed closure digests.
        def local(parent, name, checksum, budget):
            if not isinstance(name, str) or not name or ":" in name or "\\" in name or any(x in ("", ".", "..") for x in name.split("/")):
                raise ValueError("Door audio requires a portable Project-local relative path")
            file = Path(os.path.abspath(parent.parent / name))
            if not file.is_relative_to(project.parent) or not file.is_relative_to(self.root) or file.resolve(strict=True) != file or not file.is_file():
                raise ValueError("Door audio dependency must be a regular Project-local file without symlinks")
            size = file.stat().st_size
            if not 0 < size <= budget:
                raise ValueError("Door audio dependency exceeds byte budget")
            with file.open("rb") as stream:
                raw = stream.read(budget + 1)
            observed = hashlib.sha256(raw).hexdigest()
            if len(raw) != size or file.stat().st_size != size or observed != checksum:
                raise ValueError("Door audio dependency checksum mismatch")
            relative = file.relative_to(self.root)
            if relative in self.inputs and self.inputs[relative] != observed:
                raise ValueError("Door audio dependency changed during collection")
            self.inputs[relative] = observed
            return file, raw

        if not isinstance(binding, dict) or type(binding.get("version")) is not int or binding["version"] != 1 or set(binding) != {"version", "asset_manifest", "sha256"}:
            raise ValueError("Door audio slot v1 requires asset_manifest and sha256")
        manifest, raw = local(project, binding["asset_manifest"], binding["sha256"], 1024*1024)
        data = _strict_audio_manifest(raw)
        run = data["runtime"]
        if (data["asset"]["type"] != "AudioAsset" or
                not isinstance(data["asset"]["id"], str) or not data["asset"]["id"] or
                not isinstance(data["license"]["id"], str) or not data["license"]["id"] or
                data["license"].get("redistribution") is not True or
                not isinstance(data["dependencies"], list) or data["dependencies"] or run["format"] != "wav" or
                data["compatibility"]["engine"] != ">=0.1.0" or
                data["compatibility"]["fate_asset_protocol"] != ">=0.1 <0.2"):
            raise ValueError("Unsupported Door AudioAsset manifest")
        _, wav = local(manifest, run["entry"], run["sha256"], 192044)
        # Same small canonical v1 header slice: no extra chunks or compression.
        import struct
        if (len(wav) < 46 or wav[:4] != b"RIFF" or wav[8:16] != b"WAVEfmt " or
                struct.unpack_from("<I", wav, 4)[0] != len(wav)-8 or
                struct.unpack_from("<IHHIIHH", wav, 16) != (16, 1, 1, 48000, 96000, 2, 16) or
                wav[36:40] != b"data" or struct.unpack_from("<I", wav, 40)[0] != len(wav)-44 or (len(wav)-44) % 2):
            raise ValueError("Door audio v1 requires canonical mono PCM16 48 kHz WAV")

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
        # Inspect duplicate keys too; normal publication must never silently
        # omit a newly declared feature while its runtime path is unavailable.
        raw=project.read_bytes()
        if hashlib.sha256(raw).hexdigest()!=self.inputs[project.relative_to(self.root)]:
            raise ValueError("Project changed during collection")
        if _scene_feature_count(json.loads(raw,object_pairs_hook=_Pairs)):
            raise ValueError("Scene feature runtime not ready")
        if data.get("version") == 2:
            raise ValueError("Project v2 is review-only; native staging/export does not admit it")
        self.project_recipe = self.ref(project,data["recipe"]).relative_to(self.root)
        recipe_file = self.root / self.project_recipe
        recipe_raw = recipe_file.read_bytes()
        if hashlib.sha256(recipe_raw).hexdigest() != self.inputs[self.project_recipe]:
            raise ValueError("Recipe changed during collection")
        recipe = _audio_recipe(recipe_raw)
        lock = self.ref(project,data["brick_lockfile"])
        packages = self.read(lock)["packages"]
        selected = {step["brick"] for step in recipe["steps"]}
        found = set()
        brick_ids = {}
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
            for alias in aliases:
                brick_ids[alias] = manifest["id"]
            if manifest["dependencies"] or manifest.get("asset_dependencies"):
                raise ValueError("Unresolved transitive Brick dependencies")
        if found != selected:
            raise ValueError("A selected Recipe Brick is missing")
        self.asset(self.ref(project,data["asset_manifest"]))
        for step in recipe["steps"]:
            bindings = step.get("slot_bindings")
            if isinstance(bindings, dict) and "audio.open_close" in bindings:
                if brick_ids[step["brick"]] != "fate.door.basic":
                    raise ValueError("Door audio slot requires the locked Door Brick")
                if not step.get("instance_id") or set(bindings) != {"audio.open_close"}:
                    raise ValueError("Door audio requires stable instance_id and the explicit audio.open_close slot")
                self.door_audio(project, bindings["audio.open_close"])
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
