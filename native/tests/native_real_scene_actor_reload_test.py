"""Private opt-in original scene + distinct original actor cold reload gate."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ID = "qa-peer-original"


def require(condition, description):
    if not condition:
        raise RuntimeError(description)


def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("author_driver", type=Path)
    p.add_argument("runtime", type=Path)
    p.add_argument("original_project", type=Path)
    p.add_argument("peer_asset_directory", type=Path)
    p.add_argument("output", type=Path, nargs="?", help="new persistent evidence directory; omitted uses isolated temporary proof")
    p.add_argument("--render", action="store_true", help="also run actual dual-actor orbit+stereo while bound")
    p.add_argument("--single-log", type=Path, help="actual single original runtime trace to demand byte-identical primary behavior")
    a = p.parse_args()
    require(not a.single_log or a.render, "--single-log needs --render")
    driver = a.author_driver.resolve(strict=True)
    runtime = a.runtime.resolve(strict=True)
    original = a.original_project.resolve(strict=True)
    peer = a.peer_asset_directory.resolve(strict=True)
    temporary = tempfile.TemporaryDirectory(prefix="fate-real-actor-gate-") if not a.output else None
    out = a.output.resolve() if a.output else Path(temporary.name) / "proof"
    out.mkdir()
    stage = out / "project"
    shutil.copytree(original.parent, stage)
    peer_dir = stage / "peer-pixie"
    shutil.copytree(peer, peer_dir)
    project = stage / original.name
    before = project.read_bytes()
    descriptor = json.loads(before)
    require("additional_actors" not in descriptor, "expected single original player")
    asset_files = lambda: {str(f.relative_to(stage)): sha(f) for f in stage.rglob("*")
                           if f.is_file() and f != project}
    immutable = asset_files()
    peer_material = sha(peer_dir / "material.json")
    peer_manifest = json.loads((peer_dir / "character.asset.json").read_text())
    peer_digest = peer_manifest["runtime"]["sha256"]
    require(sha(peer_dir / peer_manifest["runtime"]["entry"]) == peer_digest, "peer payload digest")
    peer_args = ["peer-pixie/character.asset.json", "peer-pixie/material.json", peer_material]
    counter = 0

    def run(exe, *args, env=None, timeout=180):
        nonlocal counter
        counter += 1
        r = subprocess.run([str(exe), *map(str, args)], capture_output=True, text=True, env=env, timeout=timeout)
        (out / f"{counter:02}.log").write_text(r.stdout + r.stderr)
        require(r.returncode == 0, r.stdout + r.stderr)
        return r.stdout

    def author(mode, *args):
        return run(driver, project, mode, *args)

    def inspected():
        s = author("inspect").splitlines()
        prim = [x for x in s if x.startswith("primary,")]
        peers = [x for x in s if x.startswith("peer,")]
        require(len(prim) == 1 and len(peers) <= 1, "bad cold inspect")
        return prim[0], peers

    def unchanged_assets():
        require(asset_files() == immutable, "source asset or Recipe changed")
        document = json.loads(project.read_bytes())
        document.pop("additional_actors", None)
        require(document == descriptor, "unrelated descriptor changed")

    def native_cold(label, expected_peer):
        text = run(runtime, "--check-project", project)
        require(("Additional actor " + ID in text) == expected_peer, "native cold peer identity")
        save = out / f"world-{label}.json"
        text = run(runtime, "--check-save", project, save)
        require("restored a disk snapshot in a new process" in text, "actual Rust world cold restore failed")
        return json.loads(save.read_text())["layout_sha256"]

    primary, peers = inspected()
    require(not peers, "initial peer exists")
    require(primary.split(",")[1] != peer_digest, "must use two distinct original assets")
    layout = native_cold("before", False)
    author("reject-bind", *peer_args)
    require(project.read_bytes() == before, "failed binding changed descriptor")
    author("bind", *peer_args)
    bound = project.read_bytes()
    p0, peers = inspected()
    expected_peer_prefix = f"peer,{ID},{peer_digest},{peer_material},"
    require(p0 == primary and peers == [expected_peer_prefix + "0,-0.02,1.4,45"], "bound identity/transform")
    unchanged_assets()
    require(native_cold("bound", True) == layout, "peer binding mutated world layout")
    author("reject-second", *peer_args)
    require(project.read_bytes() == bound, "second actor rejection changed descriptor")
    trace_counts = {}
    if a.render:
        env = dict(os.environ, FATE_NATIVE_RENDERER="vulkan", LP_NUM_THREADS="1",
                   FATE_NATIVE_SMOKE_GAIT_PHASE="1", FATE_NATIVE_SMOKE_SOLE_TRACE="1",
                   FATE_NATIVE_SMOKE_SOLE_MATERIAL="Fate_BaseBody_Neutral",
                   FATE_NATIVE_SMOKE_STREET_CAMERA="orbit-wide",
                   FATE_NATIVE_SMOKE_STREET_POSE_CAPTURE=str(out / "captures"),
                   FATE_NATIVE_SMOKE_STEREO_CAPTURE="1")
        env.pop("DISPLAY", None)
        (out / "xdg").mkdir(mode=0o700)
        env["XDG_RUNTIME_DIR"] = str(out / "xdg")
        # Full runtime stdout is text; pixel bytes go only to the dedicated evidence dir.
        text = run(runtime, "--smoke-project-headless", project, env=env, timeout=600)
        require(text.count("OwnedStereoSameFrame,") == 12 and
                all(line.endswith(",1") for line in text.splitlines() if line.startswith("OwnedStereoSameFrame,")),
                "native dual-actor same-GPU-frame stereo failed")
        require(f"AdditionalActorBinding,{ID}," in text, "runtime no longer owns the signed actor ID")
        log = out / f"{counter:02}.log"
        verifier = Path(__file__).resolve().parents[1] / "authoring/character/verify_original_runtime_orbit.py"
        run(sys.executable, verifier, log, out / "captures", out / "runtime-receipt.json")
        if a.single_log:
            single = a.single_log.read_text().splitlines()
            pair = text.splitlines()
            for tag, count in {"Sole":168, "Gait":168, "Support":168, "SupportSolve":336,
                               "StreetCamera":168, "StreetJoltCloth":168, "StreetGarmentContact":168}.items():
                x = [row for row in single if row.startswith(tag + ",")]
                y = [row for row in pair if row.startswith(tag + ",")]
                require(len(x) == len(y) == count and x == y, f"{tag}: pair changed primary trace")
                trace_counts[tag] = count
    for mode in ("reject-place", "reject-unknown"):
        author(mode)
        require(project.read_bytes() == bound, "rejected placement changed descriptor")
    author("place")
    p0, peers = inspected()
    require(p0 == primary and peers == [expected_peer_prefix + "0.5,-0.02,1.9,-45"], "moved peer identity/transform")
    unchanged_assets()
    require(native_cold("moved", True) == layout, "peer placement mutated world layout")
    author("remove")
    p0, peers = inspected()
    require(p0 == primary and not peers, "removed wrong actor")
    require(project.read_bytes() == before, "removal did not exactly restore original descriptor")
    unchanged_assets()
    require(native_cold("removed", False) == layout, "peer removal mutated world layout")
    receipt = {"primary_binding": primary, "peer_asset_sha256": peer_digest,
               "peer_material_sha256": peer_material, "stable_peer_id": ID,
               "world_layout_sha256": layout, "cold_runtime_checks": 4,
               "rust_disk_restore_checks": 4, "unchanged_project_asset_files": len(immutable),
               "negative_authoring_cases": 4, "descriptor_roundtrip_exact": True,
               "native_pair_render_requested": a.render, "exact_single_pair_primary_trace_rows": trace_counts, "artistic_acceptance": False}
    (out / "receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print(json.dumps(receipt, indent=2))


if __name__ == "__main__":
    main()
