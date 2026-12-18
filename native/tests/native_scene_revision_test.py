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
        # macOS may supply a system temp directory under the /var alias.
        # Resolve only the test sandbox root; the importer still rejects links on input.
        stage = Path(name).resolve(strict=True)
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

        # Publish only the closure reached from the new manifest, then boot a
        # relocated project from another cwd using its own native sibling kernel.
        binary = Path(runtime)
        kernel = binary.with_name("fate_world_kernel"+binary.suffix)
        bundle = stage/"installed-bundle"
        packed = subprocess.run([sys.executable,"-B",str(source/"native/stage_native_project.py"),
            "--root",str(stage),"--project",str(project),"--runtime",runtime,"--kernel",str(kernel),
            "--output",str(bundle),"--verify"],text=True,capture_output=True,timeout=50)
        assert packed.returncode == 0, packed.stdout+packed.stderr
        index = json.loads((bundle/"bundle.json").read_text())
        paths = {item["path"]:item["sha256"] for item in index["files"]}
        bundled_payload = "project/native/fixtures/"+preview["entry"]
        assert paths[bundled_payload] == preview["input_sha256"]
        assert "project/native/fixtures/navigation_ring.glb" not in paths
        assert "project/changed-room.glb" not in paths
        assert (bundle/bundled_payload).read_bytes() == updated
        relocated = bundle/"bin/fate_native_room"
        save = bundle/"relocated.save.json"
        boot = subprocess.run([str(relocated),"--check-save",index["project"],str(save)],
                              cwd=bundle,text=True,capture_output=True,timeout=30)
        assert boot.returncode == 0, boot.stdout+boot.stderr
        assert json.loads(save.read_text())["layout_sha256"] == changed
        if "--graphics" in sys.argv:
            smoke = subprocess.run([str(relocated),"--smoke-project-headless",index["project"]],
                                   cwd=bundle,text=True,capture_output=True,timeout=30)
            assert smoke.returncode == 0, smoke.stdout+smoke.stderr
            assert "GPU smoke test submitted 132 frames" in smoke.stdout
            print("Relocated cooked room: actual runtime, collision, audio and software Vulkan 132-frame run passed.")
        print("Original Scene Asset: stale declarations rejected; the relocated runtime includes only the verified new scene revision and preserves its save identity.")


if __name__ == "__main__":
    main(sys.argv[1],Path(sys.argv[2]))
