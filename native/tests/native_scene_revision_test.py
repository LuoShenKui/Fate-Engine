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
        original = glb.read_bytes()
        updated = translate_far_tile(original)
        glb.write_bytes(updated)
        rejected = run("--check-project",ok=False)
        assert "GLB checksum mismatch" in rejected.stderr
        glb.write_bytes(original)

        candidate = stage/"changed-room.glb"
        candidate.write_bytes(updated)
        command = [sys.executable, "-B", str(source/"native/import_scene_revision.py"),
                   "--runtime", runtime, "--source", str(candidate), "--manifest", str(manifest),
                   "--version", "0.1.1"]
        def cook(*options, ok=True):
            p = subprocess.run([*command,*options],text=True,capture_output=True,timeout=40)
            assert (p.returncode == 0) == ok, p.stdout + p.stderr
            return json.loads(p.stdout) if ok else p.stderr

        previous = manifest.read_bytes()
        preview = cook()
        assert preview == cook() and manifest.read_bytes() == previous
        assert not (fixtures/"scene-revisions").exists()
        approve = ("--expect-manifest",preview["expected_manifest_sha256"],
                   "--expect-input",preview["input_sha256"])
        assert preview["input_sha256"] == hashlib.sha256(updated).hexdigest()

        glb.write_bytes(original+b"unexpected")
        assert "installed GLB does not match" in cook(ok=False)
        glb.write_bytes(original)

        manifest.write_bytes(previous+b" ")
        assert "manifest changed since preview" in cook(*approve,ok=False)
        manifest.write_bytes(previous)
        candidate.write_bytes(translate_far_tile(updated))
        assert "input changed since preview" in cook(*approve,ok=False)
        candidate.write_bytes(b"not a GLB")
        assert "native importer rejected" in cook(ok=False)
        candidate.write_bytes(updated)

        restricted = json.loads(previous)
        restricted["license"]["derivatives"] = False
        manifest.write_text(json.dumps(restricted),encoding="utf-8")
        assert "does not authorize" in cook(ok=False)
        manifest.write_bytes(previous)
        existing_payload = manifest.parent/preview["entry"]
        existing_payload.parent.mkdir()
        existing_payload.write_bytes(b"occupied wrong bytes")
        assert "immutable revision" in cook(*approve,ok=False)
        assert manifest.read_bytes() == previous and existing_payload.read_bytes() == b"occupied wrong bytes"
        existing_payload.unlink()

        assert cook(*approve) == preview
        installed = json.loads(manifest.read_bytes())
        prior = json.loads(previous)
        assert installed["asset"]["id"] == prior["asset"]["id"]
        assert installed["asset"]["version"] == "0.1.1" and existing_payload.read_bytes() == updated
        for key in ("license","provenance","compatibility","semantic","dependencies"):
            assert installed[key] == prior[key]
        assert glb.read_bytes() == original
        run("--check-project")
        changed = layout(stage/"changed.json")
        assert baseline != changed == layout(stage/"rebuilt.json")
        print("Original Scene Asset: stale declared digest rejected; explicit GLB revision reimported into fresh native/physics processes with reproducible new save identity.")


if __name__ == "__main__":
    main(sys.argv[1],Path(sys.argv[2]))
