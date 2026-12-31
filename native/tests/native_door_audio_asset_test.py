"""Actual native signed Door/Trigger audio closure and optional shipping GPU smoke.
Fixture uses original bounded nonmusic click only, no external assets.
"""
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile

test, runtime, source = (Path(x).resolve() for x in sys.argv[1:4])
graphics = "--headless" in sys.argv[4:]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def write(path, data):
    path.write_text(json.dumps(data, indent=2) + "\n")


def run(*args, ok=True, expected=None, cwd=None):
    p = subprocess.run(args, cwd=cwd, capture_output=True, text=True, timeout=90)
    out = p.stdout + p.stderr
    print(out, end="")
    assert (p.returncode == 0) == ok, (args, p.returncode)
    if expected:
        assert expected in out, out
    return out


def click():
    frames = 2048
    pcm = b"".join(struct.pack("<h", (frames - i) * (4 if i % 11 < 5 else -4))
                   for i in range(frames))
    return (b"RIFF" + struct.pack("<I", 36 + len(pcm)) + b"WAVEfmt " +
            struct.pack("<IHHIIHH", 16, 1, 1, 48000, 96000, 2, 16) +
            b"data" + struct.pack("<I", len(pcm)) + pcm)


with tempfile.TemporaryDirectory(prefix="fate-door-audio-v1-") as tmp:
    work = Path(tmp)
    root = work / "source"
    fixtures = root / "native/fixtures"
    shutil.copytree(source / "native/fixtures", fixtures)
    ramp = root / "style/profiles/anime"
    ramp.mkdir(parents=True)
    shutil.copy2(source / "style/profiles/anime/programmable-cel-v1.json", ramp)
    for pkg in ("door", "trigger_zone"):
        target = root / "systems/brick/packages" / pkg
        target.mkdir(parents=True)
        shutil.copy2(source / "systems/brick/packages" / pkg / "manifest.json", target)
    lock = fixtures / "navigation.brick.lock.json"
    packages = json.loads(lock.read_text())
    trigger_manifest = root / "systems/brick/packages/trigger_zone/manifest.json"
    trigger = json.loads(trigger_manifest.read_text())
    packages["packages"].append({
        "package": trigger["id"], "version": trigger["version"],
        "source": {"type": "dir", "uri": "file://../../systems/brick/packages/trigger_zone"},
        "checksum": "sha256:" + sha(trigger_manifest), "license": trigger["license"],
        "compat": {"engine": trigger["engine_compat"], "contract": trigger["contract_version"]}})
    write(lock, packages)
    project = fixtures / "navigation.project.json"
    recipe = fixtures / "navigation.recipe.json"
    authored = json.loads(recipe.read_text())
    # Match the existing real Trigger/Door editor shipping fixture. The
    # earlier x=5.7 side Door is valid for the CPU non-jumping route, but
    # outside ordinary interaction reach at airborne OnLeave in player smoke.
    authored["steps"] = [authored["steps"][0],
        {"brick": "door", "instance_id": "side_door", "position_meters": [3.6, 0, 1.35], "params": {"locked": False}},
        {"brick": "trigger_zone", "instance_id": "zone_ui", "position_meters": [5.25, .5, 1.35],
         "half_extents_meters": [.5, 1, .45], "params": {"enabled": True}}]
    authored["params"] = {"event_links": [{"from": "zone_ui", "to": "side_door", "event": edge, "action": "Interact"}
                                             for edge in ("OnEnter", "OnLeave")]}
    wav = fixtures / "door-click.wav"
    wav.write_bytes(click())
    manifest = fixtures / "door-click.asset.json"
    asset = {"asset": {"id": "fate.fixture.original-door-click", "name": "Original short click", "version": "0.1.0", "type": "AudioAsset"},
             "runtime": {"format": "wav", "entry": wav.name, "sha256": sha(wav)},
             "compatibility": {"engine": ">=0.1.0", "fate_asset_protocol": ">=0.1 <0.2"},
             "license": {"id": "Fate-Internal-Original", "redistribution": True},
             "dependencies": []}
    write(manifest, asset)
    authored["steps"][1]["slot_bindings"] = {"audio.open_close": {"version": 1, "asset_manifest": manifest.name, "sha256": sha(manifest)}}
    write(recipe, authored)
    run(runtime, "--check-project", project)
    run(test, project, "--check-bound", work / "bound-audio.save.json",
        expected="Actual signed Door audio: Rust/Jolt OnUsed enter/leave PCM")
    kernel = runtime.with_name("fate_world_kernel" + runtime.suffix)

    def reject_both(tag, native_error, stage_error):
        run(runtime, "--check-project", project, ok=False, expected=native_error)
        run(sys.executable, "-B", source / "native/stage_native_project.py",
            "--root", root, "--project", project, "--runtime", runtime, "--kernel", kernel,
            "--output", work / ("reject-" + tag), ok=False, expected=stage_error)

    for tag, version in (("float-version", 1.0), ("bool-version", True)):
        bad_recipe = json.loads(json.dumps(authored))
        bad_recipe["steps"][1]["slot_bindings"]["audio.open_close"]["version"] = version
        write(recipe, bad_recipe)
        reject_both(tag, "Door audio slot v1 requires", "Door audio slot v1 requires")

    bad_recipe = json.loads(json.dumps(authored))
    bad_recipe["steps"][2]["slot_bindings"] = bad_recipe["steps"][1]["slot_bindings"]
    write(recipe, bad_recipe)
    reject_both("non-door", "Door audio slot requires the locked Door Brick", "Door audio slot requires the locked Door Brick")

    raw_recipe = json.dumps(authored)
    token = '"audio.open_close": {"version": 1'
    assert raw_recipe.count(token) == 1
    recipe.write_text(raw_recipe.replace(token, '"audio.open_close": {"version": 1, "version": 1'))
    reject_both("duplicate-binding", "Duplicate Door audio Recipe binding key", "Duplicate Door audio Recipe binding key")
    # A later empty binding object may not erase an earlier audio-bearing one.
    token = json.dumps({"slot_bindings": authored["steps"][1]["slot_bindings"]})[1:-1]
    assert raw_recipe.count(token) == 1
    recipe.write_text(raw_recipe.replace(token, token + ', "slot_bindings": {}'))
    reject_both("overwritten-binding", "Duplicate Door audio Recipe binding key", "Duplicate Door audio Recipe binding key")
    token = json.dumps({"audio.open_close": authored["steps"][1]["slot_bindings"]["audio.open_close"]})[1:-1]
    assert raw_recipe.count(token) == 1
    recipe.write_text(raw_recipe.replace(token, token + ', "audio.open_close": {}'))
    reject_both("duplicate-slot", "Duplicate Door audio Recipe binding key", "Duplicate Door audio Recipe binding key")
    token = json.dumps({"steps": authored["steps"]})[1:-1]
    assert raw_recipe.count(token) == 1
    recipe.write_text(raw_recipe.replace(token, token + ', "steps": []'))
    reject_both("overwritten-steps", "Duplicate Door audio Recipe binding key", "Duplicate Door audio Recipe binding key")
    # Unrelated legacy duplicates remain unaffected even with the explicit audio slot.
    recipe.write_text(raw_recipe.replace('"name":', '"name": "legacy ignored", "name":', 1))
    run(runtime, "--check-project", project)
    # Same actual staging collector, no duplicate bundle copy.
    sys.path.insert(0, str(source / "native"))
    from stage_native_project import Closure
    positive = Closure(root)
    positive.collect(project)
    assert positive.inputs[manifest.relative_to(root)] == sha(manifest)
    assert positive.inputs[wav.relative_to(root)] == sha(wav)

    # New manifest raw duplicate keys refuse after exact checksum admission.
    raw_asset = json.dumps(asset)
    token = '"format": "wav"'
    assert raw_asset.count(token) == 1
    manifest.write_text(raw_asset.replace(token, token + ', "format": "wav"'))
    bad_recipe = json.loads(json.dumps(authored))
    bad_recipe["steps"][1]["slot_bindings"]["audio.open_close"]["sha256"] = sha(manifest)
    write(recipe, bad_recipe)
    reject_both("duplicate-manifest", "Duplicate Door AudioAsset manifest key", "Duplicate Door AudioAsset manifest key")
    for field in ("asset", "license"):
        for tag, identifier in (("numeric", 1), ("bool", True), ("empty", "")):
            bad_asset = json.loads(json.dumps(asset))
            bad_asset[field]["id"] = identifier
            write(manifest, bad_asset)
            bad_recipe["steps"][1]["slot_bindings"]["audio.open_close"]["sha256"] = sha(manifest)
            write(recipe, bad_recipe)
            reject_both(f"{field}-{tag}-id", "Unsupported Door AudioAsset manifest",
                        "Unsupported Door AudioAsset manifest")
    # An exact hash of an oversized new audio manifest still cannot trigger
    # an unbounded native or packaging read.
    manifest.write_bytes(b" " * (1024*1024+1))
    bad_recipe["steps"][1]["slot_bindings"]["audio.open_close"]["sha256"] = sha(manifest)
    write(recipe, bad_recipe)
    reject_both("oversize-manifest", "Door AudioAsset manifest over import budget", "Door audio dependency exceeds byte budget")
    write(manifest, asset)
    write(recipe, authored)

    # Corrupt payload and manifest independently; exact path/format gates.
    wav.write_bytes(click()[:-1] + b"\x7f")
    run(runtime, "--check-project", project, ok=False, expected="Door AudioAsset WAV checksum mismatch")
    wav.write_bytes(click())
    manifest.write_bytes(manifest.read_bytes() + b" ")
    run(runtime, "--check-project", project, ok=False, expected="Door AudioAsset manifest checksum mismatch")
    write(manifest, asset)
    bad = dict(asset)
    bad["runtime"] = dict(asset["runtime"], entry="../door-click.wav")
    write(manifest, bad)
    altered = json.loads(json.dumps(authored))
    altered["steps"][1]["slot_bindings"]["audio.open_close"]["sha256"] = sha(manifest)
    write(recipe, altered)
    reject_both("bad-path", "portable Project-local relative path", "portable Project-local relative path")
    malformed = bytearray(click())
    malformed[22] = 2  # re-signed but unsupported stereo
    wav.write_bytes(malformed)
    bad["runtime"] = dict(asset["runtime"], sha256=sha(wav))
    write(manifest, bad)
    altered["steps"][1]["slot_bindings"]["audio.open_close"]["sha256"] = sha(manifest)
    write(recipe, altered)
    reject_both("bad-wav", "canonical mono PCM16 48 kHz WAV", "canonical mono PCM16 48 kHz WAV")
    wav.write_bytes(click())
    write(manifest, asset)
    write(recipe, authored)
    bundle = work / "bundle"
    run(sys.executable, "-B", source / "native/stage_native_project.py",
        "--root", root, "--project", project, "--runtime", runtime, "--kernel", kernel,
        "--output", bundle, "--verify")
    indexed = {entry["path"]: entry["sha256"] for entry in json.loads((bundle / "bundle.json").read_text())["files"]}
    rel = "project/native/fixtures/"
    assert indexed[rel + wav.name] == sha(wav) and indexed[rel + manifest.name] == sha(manifest)
    shutil.rmtree(root)
    isolated = bundle.rename(work / "relocated")
    executable = isolated / "bin" / ("fate_native_room" + runtime.suffix)
    run(executable, "--check-bundle", cwd=work)
    if graphics:
        output = run(executable, "--smoke-bundle-headless", cwd=work)
        assert "Reviewed Door audio OnUsed,side_door,open" in output and "Reviewed Door audio OnUsed,side_door,close" in output
        assert "Door OnUsed open/close produced finite spatial PCM" in output
    # Actual sealed bundle integrity check, before world startup.
    (isolated / (rel + wav.name)).unlink()
    run(executable, "--check-bundle", cwd=work, ok=False, expected=wav.name)
    print("Signed Door audio AudioAsset actual CPU action/hold/denial/restore; relocation and missing bytes refusal.")
