#!/usr/bin/env python3
"""Audit actual relocated owner-private original player bundle smoke evidence."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys

FRAME_COUNTS = {"Sole": 168, "Gait": 168, "Support": 168, "SupportSolve": 336,
                "StreetCamera": 168, "StreetJoltCloth": 168, "StreetGarmentContact": 168}
CAPTURE_FRAMES = (26, 40, 49, 60, 71, 82, 93, 105, 118, 140, 155, 167)


def require(condition, reason):
    if not condition:
        raise RuntimeError(reason)


def digest(p):
    with p.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def read(p):
    return json.loads(p.read_text())


def verify(a):
    bundle = a.bundle.resolve(strict=True)
    require(not a.old_source.exists() and not a.old_source.is_symlink(), "source path remains visible")
    require(not a.output.exists(), "receipt must be new")
    manifest_file = bundle / "bundle.json"
    manifest = read(manifest_file)
    manifest_sha = digest(manifest_file)
    require(manifest["purpose"] == "private-owner-validation-not-for-redistribution",
            "owner-only license scope missing")
    entries = manifest["files"]
    paths = {item["path"] for item in entries}
    require(len(paths) == len(entries), "duplicate bundle entries")
    for item in entries:
        rel = Path(item["path"])
        path = bundle / rel
        require(not rel.is_absolute() and ".." not in rel.parts and path.is_file() and
                path.resolve(strict=True) == path and not path.is_symlink(),
                f"nonportable bundle path: {rel}")
        require(digest(path) == item["sha256"], f"manifest digest mismatch: {rel}")
    require(not any(p.is_symlink() for p in bundle.rglob("*")), "bundle contains symlink")
    require({str(p.relative_to(bundle)) for p in bundle.rglob("*") if p.is_file()} ==
            paths | {"bundle.json"}, "unmanifested source/other files in relocated bundle")
    require(not any(Path(x).suffix in {".blend", ".py", ".cpp", ".hpp", ".h", ".rs"} for x in paths),
            "authoring source or tool leaked into package")
    runtime = bundle / "bin/fate_native_room"
    kernel = bundle / "bin/fate_world_kernel"
    require({p.name for p in (bundle/"bin").iterdir()} == {runtime.name, kernel.name}, "unexpected executable/tool")
    require(runtime != a.pinned_player.resolve(strict=True) and digest(runtime) == digest(a.pinned_player),
            "relocated runtime not exact pinned shipping player")
    require(kernel != a.pinned_kernel.resolve(strict=True) and digest(kernel) == digest(a.pinned_kernel),
            "relocated kernel not exact pinned kernel")
    project = bundle / manifest["project"]
    doc = read(project)
    actors = [doc["character"], *[peer["character"] for peer in doc.get("additional_actors", [])]]
    require(len(actors) == (2 if a.pair else 1), "unexpected signed actor composition")
    for actor in actors:
        asset = read(project.parent / actor["asset_manifest"])
        require(asset["asset"]["id"].startswith("fate.character.original.cooked.") and
                asset["license"]["id"] == "Fate-Internal-Original" and
                asset["license"]["redistribution"] is False and
                asset["provenance"]["source"].startswith("Fate native identity cooker; source GLB "),
                "restricted native-cooked original provenance/owner-only policy changed")
    for receipt_path, mode, graphics in (
        (a.check_receipt, "--check-bundle", "not_run"),
        (a.smoke_receipt, "--smoke-bundle-headless", "passed"),
    ):
        r = read(receipt_path)
        require(r["mode"] == mode and r["result"] == "passed" and
                r["manifest_sha256"] == manifest_sha and r["verified_file_count"] == len(entries),
                f"actual player receipt does not match relocated package: {mode}")
        require(r["stages"] == {"file_integrity":"passed","project_closure":"passed",
                               "world_kernel":"passed","offscreen_graphics_smoke":graphics},
                f"actual player receipt stages failed: {mode}")
        require(r["art_acceptance"] == "not_run" and r["graphics"]["desktop_swapchain_tested"] is False,
                "incorrect art/hardware acceptance")
        if graphics == "passed":
            require(r["graphics"]["backend"] == "Vulkan" and r["graphics"]["submitted_frames"] == 168,
                    "missing actual native final 168 frame GPU result")
    lines = a.log.read_text().splitlines()
    if a.pair:
        peer = doc["additional_actors"][0]["id"]
        require(any(line.startswith("AdditionalActorBinding,"+peer+",") for line in lines), "missing exact native peer ID")
        owned = [line.split(",")[1:] for line in lines if line.startswith("OwnedStereoSameFrame,")]
        require(owned == [[str(frame), "1"] for frame in CAPTURE_FRAMES], "owned dual-eye same-frame mismatch")
    reference_counts = {}
    if a.reference_log:
        original = a.reference_log.read_text().splitlines()
        for tag, count in FRAME_COUNTS.items():
            x = [row for row in original if row.startswith(tag+",")]
            y = [row for row in lines if row.startswith(tag+",")]
            require(x == y and len(x) == count, f"runtime primary trace changed: {tag}")
            reference_counts[tag] = count
    physical_path = a.output.with_suffix(".orbit.json")
    subprocess.run([sys.executable, str(Path(__file__).with_name("verify_original_runtime_orbit.py")),
                    str(a.log), str(a.captures), str(physical_path)], check=True)
    result = {"verified_files":len(entries),"manifest_sha256":manifest_sha,
              "shipping_player_sha256":digest(runtime),"kernel_sha256":digest(kernel),
              "project_sha256":digest(project),"check_receipt_sha256":digest(a.check_receipt),
              "smoke_receipt_sha256":digest(a.smoke_receipt),"runtime_log_sha256":digest(a.log),
              "source_path_hidden":True,"owner_internal_only":True,"source_tool_files_packaged":False,
              "signed_actor_count":len(actors),"owned_same_frame_pairs":12 if a.pair else 0,
              "exact_reference_trace_rows":reference_counts,"orbit":read(physical_path),
              "production_installer_accepted":False,"artistic_acceptance":False}
    a.output.write_text(json.dumps(result,indent=2)+"\n")
    print(json.dumps(result,indent=2))


if __name__ == "__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for key in ("bundle","old_source","pinned_player","pinned_kernel","check_receipt","smoke_receipt",
                "log","captures","output"):
        p.add_argument(key,type=Path)
    p.add_argument("--pair",action="store_true")
    p.add_argument("--reference-log",type=Path)
    verify(p.parse_args())
