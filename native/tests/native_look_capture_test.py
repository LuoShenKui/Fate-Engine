"""Verify the actual Native Runtime's authoring review output and repeatability."""

import hashlib
import json
import math
from pathlib import Path
import struct
import subprocess
import sys
import tempfile


def capture(runtime, project, out, *, expected=True):
    p = subprocess.run([runtime,"--capture-looks",project,str(out)],capture_output=True,text=True,timeout=30)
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
    assert data["pose"] == {"kind":"sampled_motion",
        "seconds":json.loads(motion.read_bytes())["duration_seconds"]/2,
        "motion_sha256":sha(motion)}
    presets = {}
    for item in authored["fidelity"]["presets"]:
        path = authored_at.parent/item["path"]
        preset = json.loads(path.read_bytes())
        presets[preset["id"]] = sha(path),sha(path.parent/preset["ramp"])
    assert len(data["images"]) == 6
    actual = {}
    for frame in data["images"]:
        png = (out/frame["file"]).read_bytes()
        assert png.startswith(b"\x89PNG\r\n\x1a\n")
        assert b"sRGB" in png
        assert list(struct.unpack(">II",png[16:24])) == frame["pixels"] == [640,480]
        key = frame["profile"],frame["camera"]
        assert key not in actual
        assert (frame["preset_sha256"],frame["ramp_sha256"]) == presets[frame["profile"]]
        assert all(len(frame[k])==3 and all(map(math.isfinite,frame[k])) for k in ("camera_eye","camera_target"))
        assert frame["camera_eye"] != frame["camera_target"]
        digest = hashlib.sha256(png).hexdigest()
        assert digest == frame["sha256"] and len(frame["linear_rgba_sha256"]) == 64
        actual[key] = (digest,frame["linear_rgba_sha256"])
    assert len(set(actual.values())) == 6
    return actual


if __name__ == "__main__":
    binary, source = sys.argv[1:]
    with tempfile.TemporaryDirectory(prefix="fate-look-evidence-") as name:
        base = Path(name)
        initial = capture(binary,source,base/"first")
        repeat = capture(binary,source,base/"repeated")
        assert repeat == initial
        capture(binary,source,base/"first",expected=False)
        assert capture(binary,source,base/"final") == initial
        print("Native look review: three signed Fidelity looks, two cameras, six distinct frames, reproducible PNG hashes.")
