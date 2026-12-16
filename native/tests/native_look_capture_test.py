"""Verify the actual Native Runtime's authoring review output and repeatability."""

import hashlib
import json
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
    assert data["renderer"] == "Vulkan offscreen" and len(data["scene_sha256"]) == 64
    assert len(data["images"]) == 6
    actual = {}
    for frame in data["images"]:
        png = (out/frame["file"]).read_bytes()
        assert png.startswith(b"\x89PNG\r\n\x1a\n")
        assert list(struct.unpack(">II",png[16:24])) == frame["pixels"] == [640,480]
        key = frame["profile"],frame["camera"]
        assert key not in actual
        digest = hashlib.sha256(png).hexdigest()
        assert digest == frame["sha256"]
        actual[key] = digest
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
