"""Lossless conversion of the exact previously signed technical clip only."""
import hashlib
import json
import os
import stat
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

SHINO = "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"
MOTION = "d861387b036211b68859c29d218a5538de35e7e425fb5d6700b4d286e53f94e2"
CHAIN = ("Root", "J_Bip_C_Hips", "J_Bip_C_Spine", "J_Bip_C_Chest",
         "J_Bip_C_UpperChest", "J_Bip_R_Shoulder", "J_Bip_R_UpperArm")


def sha(data):
    return hashlib.sha256(data).hexdigest()


# Do not pre-resolve caller arguments before admission. Trusted, quiescent
# owner-local test files; reject symlink/hardlink inputs and compare complete
# identity/size/mtime/ctime stamps across the actual descriptor read.
observed = {}


def stamp(s):
    return (s.st_dev, s.st_ino, s.st_mode, s.st_uid, s.st_gid, s.st_nlink,
            s.st_size, s.st_mtime_ns, s.st_ctime_ns)


def pinned_regular(path, limit):
    assert path.is_absolute() and path.resolve(strict=True) == path
    pre = path.lstat()
    assert stat.S_ISREG(pre.st_mode) and pre.st_uid == os.getuid() and pre.st_nlink == 1 and not pre.st_mode & 0o022
    assert 0 < pre.st_size <= limit
    pin = stamp(pre)
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK | os.O_CLOEXEC)
    try:
        assert stamp(os.fstat(fd)) == pin
        chunks = []
        left = pre.st_size
        while left:
            block = os.read(fd, min(left, 65536))
            assert block
            chunks.append(block)
            left -= len(block)
        assert os.read(fd, 1) == b""
        assert stamp(os.fstat(fd)) == pin
    finally:
        os.close(fd)
    assert path.resolve(strict=True) == path and stamp(path.lstat()) == pin
    assert observed.setdefault(path, pin) == pin
    return b"".join(chunks)


def exact(path, pin, limit):
    data = pinned_regular(path, limit)
    assert sha(data) == pin
    return data


def write_new(path, data):
    with path.open("xb") as stream:
        stream.write(data)


def convert(shino, receipt, wrong_rest=False):
    magic, version, total, n, kind = struct.unpack_from("<4sIIII", shino)
    assert (magic, version, total, kind) == (b"glTF", 2, len(shino), 0x4e4f534a)
    assert 0 < n <= len(shino) - 20
    actor = json.loads(shino[20:20+n])
    assert not actor.get("animations")
    nodes = actor["nodes"]
    indices = []
    for name in CHAIN:
        match = [i for i, node in enumerate(nodes) if node.get("name") == name]
        assert len(match) == 1
        indices.append(match[0])
    parents = {}
    for i, node in enumerate(nodes):
        for child in node.get("children", []):
            assert child not in parents
            parents[child] = i
    assert indices[0] not in parents
    assert [parents[x] for x in indices[1:]] == indices[:-1]
    chain = []
    for i, source in enumerate(indices):
        old = nodes[source]
        assert "matrix" not in old and all(x in old for x in ("translation", "rotation", "scale"))
        row = {key: old[key] for key in ("name", "translation", "rotation", "scale")}
        if i+1 < len(indices):
            row["children"] = [i+1]
        chain.append(row)
    if wrong_rest:
        # Negative: deliberately wrong rest, same unchanged animation stream.
        chain[-1]["translation"] = list(chain[-1]["translation"])
        chain[-1]["translation"][0] += .01
    assert set(receipt) == {"version", "duration_seconds", "tracks"}
    assert receipt["version"] == 1 and receipt["duration_seconds"] == 1
    assert len(receipt["tracks"]) == 1
    track = receipt["tracks"][0]
    assert set(track) == {"node", "rotation_xyzw"} and track["node"] == CHAIN[-1]
    keys = track["rotation_xyzw"]
    assert len(keys) == 3 and all(len(k) == 5 for k in keys)
    assert [k[0] for k in keys] == [0, .5, 1]
    # Native v1 decoder already consumes float32. No altered key, curve,
    # normalization, rescaling or interpolation change.
    clock = struct.pack("<3f", *(k[0] for k in keys))
    quats = struct.pack("<12f", *(q for k in keys for q in k[1:]))
    binary = clock + quats
    doc = {
        "asset": {"version": "2.0", "generator": "Fate exact native v1 technical clip conversion"},
        "scene": 0, "scenes": [{"nodes": [0]}], "nodes": chain,
        "buffers": [{"byteLength": len(binary)}],
        "bufferViews": [{"buffer": 0, "byteOffset": 0, "byteLength": len(clock)},
                        {"buffer": 0, "byteOffset": len(clock), "byteLength": len(quats)}],
        "accessors": [{"bufferView": 0, "componentType": 5126, "count": 3, "type": "SCALAR", "min": [0], "max": [1]},
                      {"bufferView": 1, "componentType": 5126, "count": 3, "type": "VEC4"}],
        "animations": [{"name": "Existing Shino arm technical clip",
                        "samplers": [{"input": 0, "output": 1, "interpolation": "LINEAR"}],
                        "channels": [{"sampler": 0, "target": {"node": len(chain)-1, "path": "rotation"}}]}],
    }
    js = json.dumps(doc, separators=(",", ":"), allow_nan=False).encode()
    js += b" " * ((-len(js)) % 4)
    return struct.pack("<4sIIII", b"glTF", 2, 20+len(js)+8+len(binary), len(js), 0x4e4f534a) + js + struct.pack("<II", len(binary), 0x004e4942) + binary


def main(driver, shino, source):
    assert driver.is_absolute() and driver.resolve(strict=True) == driver and driver.is_file()
    raw = exact(shino, SHINO, 32*1024*1024)
    old = exact(source, MOTION, 4096)
    doc = json.loads(old)
    base = Path(tempfile.mkdtemp(prefix="fate-shino-clip-conversion-")).resolve()
    try:
        good = convert(raw, doc)
        bad = convert(raw, doc, wrong_rest=True)
        assert good[-60:] == bad[-60:] and good != bad
        write_new(base / ".owner", b"FATE_SHINO_CLIP_CONVERSION_V1\n")
        write_new(base / "converted.glb", good)
        write_new(base / "wrong-rest.glb", bad)
        # Bind the exact generated input inode/mtime before the actual driver.
        assert pinned_regular(base / "converted.glb", 16384) == good
        assert pinned_regular(base / "wrong-rest.glb", 16384) == bad
        assert pinned_regular(base / ".owner", 128) == b"FATE_SHINO_CLIP_CONVERSION_V1\n"
        try:
            proc = subprocess.run([str(driver), str(base), str(shino), str(source), sha(good), sha(bad)],
                                  cwd=base, capture_output=True, timeout=60)
        except subprocess.TimeoutExpired as exc:
            write_new(base / "native.stdout", exc.stdout or b"")
            write_new(base / "native.stderr", exc.stderr or b"")
            write_new(base / "native.exit", b"TIMEOUT\n")
            raise
        write_new(base / "native.stdout", proc.stdout)
        write_new(base / "native.stderr", proc.stderr)
        write_new(base / "native.exit", (str(proc.returncode) + "\n").encode())
        print(proc.stdout.decode(errors="replace"), end="")
        print(proc.stderr.decode(errors="replace"), end="", file=sys.stderr)
        assert proc.returncode == 0 and b"ACTUAL_SHINO_EXISTING_CLIP_CONVERSION" in proc.stdout
        staged = list((base / "staged").iterdir())
        assert len(staged) == 1 and staged[0].is_file() and not staged[0].is_symlink()
        actual = sha(pinned_regular(staged[0], 4096))
        assert staged[0].name == "motion-" + actual + ".motion.json" and actual != MOTION
        assert exact(shino, SHINO, 32*1024*1024) == raw and exact(source, MOTION, 4096) == old
        assert pinned_regular(base / "converted.glb", 16384) == good and pinned_regular(base / "wrong-rest.glb", 16384) == bad
        assert pinned_regular(base / ".owner", 128) == b"FATE_SHINO_CLIP_CONVERSION_V1\n"
        receipt = {"original_rig_sha256": SHINO, "original_clip_sha256": MOTION,
                   "converted_animation_glb_sha256": sha(good), "negative_glb_sha256": sha(bad),
                   "actual_staged_native_v1_sha256": actual, "native_stdout_sha256": sha(proc.stdout),
                   "native_stderr_sha256": sha(proc.stderr), "native_exit_sha256": sha((base / "native.exit").read_bytes()),
                   "source_owner_inode_mtime_ctime_unchanged": True, "actual_native_equivalence": True,
                   "authored_keys": 3, "actual_animated_ancestry_nodes": 7, "no_mesh": True,
                   "project_binding_or_play": False, "art_accepted": False}
        write_new(base / "receipt.json", (json.dumps(receipt, indent=2) + "\n").encode())
        print(json.dumps(receipt, sort_keys=True))
    finally:
        # Even on native refusal or timeout, recheck the original owned source
        # metadata and every already-admitted generated input; retain all logs.
        try:
            assert exact(shino, SHINO, 32*1024*1024) == raw
            assert exact(source, MOTION, 4096) == old
            for name, cap in (("converted.glb", 16384), ("wrong-rest.glb", 16384), (".owner", 128)):
                member = base / name
                if member in observed:
                    pinned_regular(member, cap)
        finally:
            print("Retained exact disposable conversion evidence:", base, flush=True)


if __name__ == "__main__":
    assert len(sys.argv) == 4
    main(*(Path(x) for x in sys.argv[1:]))
