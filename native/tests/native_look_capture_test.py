"""Verify the actual Native Runtime's authoring review output and repeatability."""

import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def capture(runtime, project, out, *, expected=True, motion_sequence=False):
    mode = "--capture-look-motion" if motion_sequence else "--capture-looks"
    p = subprocess.run([runtime,mode,project,str(out)],capture_output=True,text=True,timeout=30)
    assert (p.returncode == 0) == expected, p.stdout + p.stderr
    if not expected:
        assert "new output directory" in p.stderr
        return
    data = json.loads((out/"look-review.json").read_text(encoding="utf-8"))
    assert data["schema"] == "fate.native.look-review.v1"
    assert data["renderer"] == "Vulkan offscreen"
    assert data["pixel_encoding"] == "sRGB from linear RGBA8 scene target"
    authored_at = Path(project)
    authored = json.loads(authored_at.read_bytes())
    sha = lambda path: hashlib.sha256(path.read_bytes()).hexdigest()
    scene_at = authored_at.parent/authored["asset_manifest"]
    scene = json.loads(scene_at.read_bytes())
    actor_at = authored_at.parent/authored["character"]["asset_manifest"]
    actor = json.loads(actor_at.read_bytes())
    assert data["scene_sha256"] == sha(scene_at.parent/scene["runtime"]["entry"])
    assert data["character_sha256"] == sha(actor_at.parent/actor["runtime"]["entry"])
    assert data["recipe_sha256"] == sha(authored_at.parent/authored["recipe"])
    assert data["material_sha256"] == sha(authored_at.parent/authored["character"]["material_profile"]["path"])
    motion = authored_at.parent/authored["character"]["motion"]["path"]
    duration = json.loads(motion.read_bytes())["duration_seconds"]
    if motion_sequence:
        assert motion.name == "shino-mesh2motion-walk.json"
        assert data["pose"]["kind"] == "sampled_sequence" and data["pose"]["motion_sha256"] == sha(motion)
        seconds = data["pose"]["seconds"]
        assert len(seconds) == 3 and all(abs(got-want)<1e-6 for got,want in zip(seconds,(0,duration/3,duration*2/3)))
    else:
        assert data["pose"] == {"kind":"sampled_motion","seconds":duration/2,"motion_sha256":sha(motion)}
        seconds = [duration/2]
    presets = {}
    for item in authored["fidelity"]["presets"]:
        path = authored_at.parent/item["path"]
        preset = json.loads(path.read_bytes())
        presets[preset["id"]] = (sha(path),sha(path.parent/preset["ramp"]),preset.get("viewport_samples",1),
            preset["key_light"],preset.get("actor_key_light"))
    assert len(data["images"]) == 6*len(seconds)
    actual = {}
    for frame in data["images"]:
        png = (out/frame["file"]).read_bytes()
        assert png.startswith(b"\x89PNG\r\n\x1a\n")
        assert b"sRGB" in png
        assert list(struct.unpack(">II",png[16:24])) == frame["pixels"] == [640,480]
        key = frame["profile"],frame["camera"],frame["frame"]
        assert 0 <= frame["frame"] < len(seconds)
        assert frame["pose_seconds"] == seconds[frame["frame"]]
        assert key not in actual
        observed = frame["preset_sha256"],frame["ramp_sha256"],frame["viewport_samples"]
        preferred = presets[frame["profile"]]
        assert observed == preferred[:3]
        for got,want in zip((frame["scene_key_light"],frame["actor_key_light"]),preferred[3:]):
            assert (got is None and want is None) or (len(got)==len(want)==3 and
                all(abs(a-b) < 1e-6 for a,b in zip(got,want)))
        assert all(len(frame[k])==3 and all(map(math.isfinite,frame[k])) for k in ("camera_eye","camera_target"))
        assert frame["camera_eye"] != frame["camera_target"]
        digest = hashlib.sha256(png).hexdigest()
        assert digest == frame["sha256"] and len(frame["linear_rgba_sha256"]) == 64
        actual[key] = (digest,frame["linear_rgba_sha256"])
    assert len(set(actual.values())) == 6*len(seconds)
    return actual


if __name__ == "__main__":
    binary, source = sys.argv[1:3]
    sequence = "--motion" in sys.argv[3:]
    coverage = "--coverage" in sys.argv[3:]
    light = "--light" in sys.argv[3:]
    with tempfile.TemporaryDirectory(prefix="fate-look-evidence-") as name:
        base = Path(name)
        initial = capture(binary,source,base/"first",motion_sequence=sequence)
        repeat = capture(binary,source,base/"repeated",motion_sequence=sequence)
        assert repeat == initial
        capture(binary,source,base/"first",expected=False,motion_sequence=sequence)
        if coverage or light:
            assert sequence
            option = "--coverage" if coverage else "--light"
            changed_profile = "classic-cel" if coverage else "bishoujo"
            preset_variant = sys.argv[sys.argv.index(option)+1]
            selected = capture(binary,preset_variant,base/"four-sample",motion_sequence=True)
            repeats = capture(binary,preset_variant,base/"four-sample-repeat",motion_sequence=True)
            assert selected == repeats
            modified = {key for key in initial if initial[key]!=selected[key]}
            assert modified == {key for key in initial if key[0]==changed_profile}
            assert capture(binary,source,base/"restored",motion_sequence=True) == initial
            print(f"Signed motion capture: {option[2:]} changed all six {changed_profile} frames; other styles, repeats and rollback unchanged.")
        elif sequence:
            original = Path(source)
            project = json.loads(original.read_bytes())
            profile = original.parent/project["character"]["material_profile"]["path"]
            material = json.loads(profile.read_bytes())
            targets = [m for m in material["materials"].values() if m.get("hair_cutout_mips")]
            assert len(targets) == 2
            for m in targets:
                m["hair_cutout_mips"] = False
            prior_profile = original.parent/"unfiltered-hair.profile.json"
            prior_profile.write_text(json.dumps(material),encoding="utf-8")
            project["character"]["material_profile"] = {"path":prior_profile.name,
                "sha256":hashlib.sha256(prior_profile.read_bytes()).hexdigest()}
            reference = original.parent/"unfiltered-hair.project.json"
            reference.write_text(json.dumps(project),encoding="utf-8")
            legacy = capture(binary,str(reference),base/"unfiltered",motion_sequence=True)
            changed=sum(initial[key]!=legacy[key] for key in initial)
            assert changed > 0
            print(f"Native motion review: 18 original Ozz walk frames reproducible, {changed} images differ when masked hair mips are disabled.")
        else:
            assert capture(binary,source,base/"final") == initial
            print("Native look review: three signed Fidelity looks, two cameras, six distinct frames, reproducible PNG hashes.")
