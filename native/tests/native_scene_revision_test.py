"""Exercise two explicit runtime revisions of the original Scene Asset."""
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile


def translate_far_tile(glb):
    magic, version, size = struct.unpack_from("<4sII", glb)
    assert (magic, version, size) == (b"glTF", 2, len(glb))
    n, kind = struct.unpack_from("<I4s", glb, 12)
    assert kind == b"JSON"
    document = json.loads(glb[20:20+n])
    document["nodes"][7]["translation"][2] += 0.25
    encoded = json.dumps(document, separators=(",", ":")).encode()
    encoded += b" " * (-len(encoded) % 4)
    remaining = glb[20 + n:]
    return (struct.pack("<4sII", magic, version, len(encoded)+20+len(remaining)) +
            struct.pack("<I4s", len(encoded), kind) + encoded + remaining)


def main(runtime, source):
    with tempfile.TemporaryDirectory(prefix="fate-scene-revision-") as name:
        stage = Path(name)
        fixtures = stage/"native/fixtures"
        shutil.copytree(source/"native/fixtures",fixtures)
        shutil.copytree(source/"systems/brick/packages/door",stage/"systems/brick/packages/door")
        ramp = stage/"style/profiles/anime"
        ramp.mkdir(parents=True)
        shutil.copyfile(source/"style/profiles/anime/programmable-cel-v1.json",ramp/"programmable-cel-v1.json")
        project = fixtures/"navigation.project.json"
        manifest = fixtures/"navigation.asset.json"
        glb = fixtures/"navigation_ring.glb"

        def run(mode, *args, ok=True):
            p = subprocess.run([runtime,mode,str(project),*map(str,args)],text=True,capture_output=True,timeout=30)
            assert (p.returncode == 0) == ok, p.stdout + p.stderr
            return p

        def layout(file):
            run("--check-save", file)
            return json.loads(file.read_text())["layout_sha256"]

        baseline = layout(stage/"baseline.json")
        updated = translate_far_tile(glb.read_bytes())
        glb.write_bytes(updated)
        rejected = run("--check-project",ok=False)
        assert "GLB checksum mismatch" in rejected.stderr

        contract = json.loads(manifest.read_text())
        # Keep the original asset ID; only declare the explicitly tested new input revision.
        contract["runtime"]["sha256"] = hashlib.sha256(updated).hexdigest()
        manifest.write_text(json.dumps(contract)+"\n",encoding="utf-8")
        run("--check-project")
        changed = layout(stage/"changed.json")
        assert baseline != changed == layout(stage/"rebuilt.json")
        print("Original Scene Asset: stale declared digest rejected; explicit GLB revision reimported into fresh native/physics processes with reproducible new save identity.")


if __name__ == "__main__":
    main(sys.argv[1],Path(sys.argv[2]))
