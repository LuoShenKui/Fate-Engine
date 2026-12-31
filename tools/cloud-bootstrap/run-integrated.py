#!/usr/bin/env python3
"""Resume the verified native Linux cache. No fetch, checkout, install or push."""
import argparse
from primary_revision_clone_guard import verify_primary_revision_clone
import collections
import csv
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import xml.etree.ElementTree as ET

# These explicit subsets are the 47 gates selected for source 4caedc79.
# A new release gate is a deliberate list edit; registration alone isn't a pass.
GROUPS = {
    "core-player": (
        """runtime_authoring_boundary player_project player_world player_boundary player_headless editor_export
        actor_frame_inputs character_ramp_guide actor_motion_registry render_actor_slots navigator_owner
        character_pair_physics project_readonly original_authored_expression peer_expression_integration
        reserved_expression_camera spring_yaw_wrap glb_import project_load world_kernel""",
        """room player editor_export_test actor_frame_inputs_test character_ramp_guide_test
        actor_motion_registry_test render_actor_slots_test navigator_owner_test character_pair_physics_test
        project_readonly_test original_authored_expression_test peer_expression_integration_test
        reserved_expression_camera_test spring_yaw_wrap_test""", ""),
    "compat-vulkan": (
        """vulkan_offscreen vulkan_viewport_target vulkan_motion_smear vulkan_sprint_ribbon
        vulkan_ramp_normal_guide ramp_normal_guide_authoring vulkan_editor_workspace
        vulkan_editor_scene_character_authoring vulkan_editor_bind_character
        vulkan_character_occluder_depth vulkan_actor_pair_occlusion vulkan_owned_pair_stereo""",
        """room character_render_test editor_workspace_test editor_bind_character_test viewport_target_test
        edit_ramp_normal_guide_test npr_occluder_depth_test""", "SHINO_VRM SHINO_WALK"),
    "original-authoring": (
        """original_dcc_head_bridge original_dcc_base_color original_dcc_physical_cook
        artist_pigment_resource_assembly artist_pigment_synthetic_signed_loader studio_project_bundle""",
        """original_dcc_head_bridge_test original_dcc_base_color_test original_dcc_physical_cook_test
        studio_project_bundle_test dcc_reviewed_cook reviewed_face_field reviewed_base_face_revision
        reviewed_original_move""",
        """DCC_HEAD_TEMPLATE_BLEND DCC_HEAD_TEMPLATE_GLB DCC_B25_ARCHIVE DCC_N130_ARCHIVE
        STUDIO_BUNDLE_TEMPLATE_GLB STUDIO_BUNDLE_BOUND_GLB"""),
    "original-physics": (
        """original_physical_cloth_project original_physical_cloth_keyed_ownership
        original_physical_cloth_reject_nonphysical""",
        "original_physical_cloth_project_test", "ORIGINAL_PHYSICAL_CLOTH_PROJECT"),
    "real-actors": (
        "real_scene_actor_reload static_actor_ground_cpu static_actor_ground_real static_actor_ground_editor_ui",
        "real_scene_actor_reload_test static_actor_ground_test editor_workspace_test",
        "REAL_ACTOR_PROJECT REAL_PEER_ASSET REAL_STATIC_GROUND_PROJECT"),
    "trigger-world": ("trigger_zone_compose vulkan_trigger_zone_compose",
                      "trigger_zone_test player", ""),
}
BASE_GROUPS = tuple(GROUPS)
GROUPS.update({
    "trigger-editor": ("trigger_zone_editor vulkan_trigger_zone_editor",
                       "trigger_zone_editor_test trigger_zone_editor_ui_test", ""),
    "trigger-door-actions": ("vulkan_trigger_door_actions vulkan_trigger_door_action_ui",
                             "trigger_zone_editor_test trigger_zone_editor_ui_test", ""),
    # This group uses the repository navigation/locked Door+Trigger fixtures
    # and generates an original short WAV in a disposable test directory.
    "door-audio": ("door_audio door_audio_asset vulkan_door_audio_asset",
                   "door_audio_test trigger_zone_test player", ""),
    "door-audio-editor": ("door_audio_editor vulkan_door_audio_editor",
                          "trigger_zone_editor_test trigger_zone_editor_ui_test player", ""),
    # Explicit legacy signed closure/restore compatibility on the repository
    # navigation fixture, with no new private asset or fixture-lock input.
    "door-audio-compat": (
        """package_closure scene_reimport static_placement_bundle doorless_bundle
        disk_snapshot editor_save vulkan_door_feedback vulkan_two_doors
        vulkan_cooked_scene_bundle vulkan_doorless_bundle vulkan_scene_viewport vulkan_offscreen""",
        "room player editor_save_test scene_viewport_test", ""),
    "original-body-diagnostics": ("original_body_v02_endpoints original_body_v03_contact",
                                  "original_body_v02_endpoint_test original_body_v03_contact_test",
                                  "ORIGINAL_BODY_V02_BASELINE_PROJECT ORIGINAL_BODY_V02_DIAGNOSTIC_PROJECT "
                                  "ORIGINAL_BODY_V03_BASELINE_PROJECT ORIGINAL_BODY_V03_DIAGNOSTIC_PROJECT"),
    "presented-body": ("original_presented_body_geometry", "room player", "PRESENTED_BODY_PROJECT"),
    "hair-l04-pose-audit": (
        "", "original_hair_l04_pose_dump",
        "HAIR_L04_SOURCE_GLB HAIR_L04_ROOT_MAP "
        "HAIR_L04_PRIOR_BASELINE_PROJECT HAIR_L04_PRIOR_V1_PROJECT HAIR_L04_PRIOR_V2_PROJECT "
        "HAIR_L04_BASELINE_PROJECT HAIR_L04_V1_PROJECT HAIR_L04_V2_PROJECT "
        "HAIR_L04_PRIOR_BASELINE_DUMP HAIR_L04_PRIOR_V1_DUMP HAIR_L04_PRIOR_V2_DUMP"),
    "reviewed-support-pivot": ("reviewed_support_pivot reviewed_support_pivot_geometry",
                               "reviewed_support_pivot_test", "REVIEWED_PIVOT_PROJECT"),
    "hair-f02-pose-audit": (
        "", "original_hair_l04_pose_dump",
        "HAIR_F02_SOURCE_GLB HAIR_F02_ROOT_MAP HAIR_F02_BASELINE_PROJECT HAIR_F02_V1_PROJECT HAIR_F02_V2_PROJECT "
        "HAIR_L04_SOURCE_GLB HAIR_L04_ROOT_MAP HAIR_L04_BASELINE_PROJECT HAIR_L04_V1_PROJECT HAIR_L04_V2_PROJECT "
        "HAIR_L04_PRIOR_BASELINE_DUMP HAIR_L04_PRIOR_V1_DUMP HAIR_L04_PRIOR_V2_DUMP"),
    "primary-character-revision": (
        "vulkan_primary_character_revision_ui", "primary_character_revision_test primary_character_revision_ui_test",
        "PRIMARY_REVISION_UI_BASELINE PRIMARY_REVISION_UI_CANDIDATE"),
    "reviewed-rolling-sole": ("reviewed_rolling_sole_verifier reviewed_visual_root_verifier reviewed_visual_root_relative", "room player", "REVIEWED_PIVOT_PROJECT"),
    "unsigned-fullrun-ozz": (
        "", "reviewed_fullrun_ozz_probe", "FULLRUN_PROBE_PROJECT FULLRUN_PROBE_REVIEW FULLRUN_PROBE_REFERENCE"),
    "garment-draft-review": (
        "original_garment_draft_review", "reviewed_garment_draft original_garment_draft_fixture", "GARMENT_DRAFT_PROJECT"),
    "sewn-identity-review": ("sewn_identity_review", "sewn_identity_review_test", ""),
    "asset-inspection": ("asset_inspection vulkan_asset_inspection_ui", "asset_inspection_test asset_inspection_ui_test", "ASSET_INSPECTION_PROJECT ASSET_INSPECTION_CANDIDATE"),
    "asset-readiness": ("asset_readiness asset_readiness_original", "asset_readiness_test", "ASSET_INSPECTION_PROJECT"),
    "eye-gaze-preview": ("eye_gaze_preview", "eye_gaze_preview_test", ""),
    "npr-overlay-order": ("npr_overlay_order", "npr_overlay_order_test", ""),
    "eye-overlay-v2": ("eye_overlay_profile vulkan_eye_overlay_order",
                       "eye_overlay_profile_test eye_overlay_order_render_test", ""),
    "eye-overlay-editor": ("edit_eye_overlay_order vulkan_eye_overlay_order_ui",
                           "edit_eye_overlay_order_test eye_overlay_order_ui_test", ""),
    "npr-stage-review": ("npr_stage_compare npr_stage_png_decode vulkan_npr_stage_review vulkan_scene_viewport", "room npr_stage_compare_test scene_viewport_test", "NPR_STAGE_PROJECT NPR_STAGE_NEGATIVE_PROJECT NPR_STAGE_CLASSIC_PROJECT"),
    "motion-audition": ("motion_audition", "motion_audition_test", ""),
    "static-revision": ("reviewed_static_revision vulkan_static_revision_ui",
                        "static_revision_test static_revision_ui_test", ""),
    "motion-audition-ui": ("vulkan_motion_audition_ui vulkan_motion_audition_held_ui",
                           "motion_audition_ui_test", "MOTION_AUDITION_PROJECT MOTION_AUDITION_FILE MOTION_AUDITION_STATIC_ASSET SHINO_VRM SHINO_WALK"),
    "composed-editor": ("composed_editor_author vulkan_composed_editor_game vulkan_composed_original_owner_game",
                        "composed_editor_game_test room player", "COMPOSED_ORIGINAL_PRIMARY COMPOSED_ORIGINAL_PEER"),
    "npr-window-ownership": ("npr_pass_schedule vulkan_window_view_ownership vulkan_window_tagged_view_ownership",
                             "npr_pass_schedule_test window_view_ownership_test",
                             "NPR_STAGE_PROJECT NPR_STAGE_NEGATIVE_PROJECT NPR_WINDOW_TAGGED_PROJECT NPR_WINDOW_TAGGED_ROOT"),
    "artist-detail-technical": ("vulkan_artist_detail_technical", "artist_detail_technical_test",
                                "NPR_STAGE_PROJECT NPR_WINDOW_TAGGED_PROJECT NPR_WINDOW_TAGGED_ROOT NPR_HAIR_DIAGNOSTIC_GUIDE NPR_HAIR_DIAGNOSTIC_RECEIPT"),
    "transition-preview": ("transition_preview transition_preview_original", "transition_preview_test",
                           "MOTION_AUDITION_PROJECT"),
    "first-hair-band-preflight": ("first_hair_band_preflight", "", ""),
    "connected-skin-split-preflight": ("connected_skin_split_preflight", "", ""),
    "skin-known-rejections": ("original_skin_geometry_known_rejections",
                              "original_skin_pose_dump",
                              "ORIGINAL_SKIN_BASELINE ORIGINAL_SKIN_V1 ORIGINAL_SKIN_V2"),
})
PREFIX = "fate_native_"
FIXTURE_PREFIX = "FATE_NATIVE_TEST_"
DEP_NAMES = {
    "picosha2": "PicoSHA2", "cgltf": "cgltf", "ozz": "ozz-animation",
    "recast": "Recast Navigation", "miniaudio": "miniaudio", "jolt": "Jolt Physics",
    "flecs": "Flecs", "sdl3": "SDL3", "bgfx_cmake": "bgfx.cmake",
    "bgfx": "bgfx", "bx": "bx", "bimg": "bimg",
}
KNOWN_INPUTS = {item for _, _, fixtures in GROUPS.values() for item in fixtures.split()}
FULLRUN_REVIEW_SHA = "f1578bac59b5889c4ebf52552b29494a176ebe0fd43b39f67be0747a6803be6f"
FULLRUN_REFERENCE_SHA = "1c5a9a0af2c089acc1e66fa007528de3a9731a283afe81fe2724aef5c58ac2ca"
HAIR_F02_ROOT_MAP_SHA = "d3c14f9c6cb57d4d7676c2c87913a921624ad44ddf80b601e641c3c59668aa2a"
HAIR_F02_SOURCE_SHA = "140b6999c64c21911f1f9c1273d5910a364641171941ef17fd131b7f130de38d"
HAIR_L04_ROOT_MAP_SHA = "fa058038cde2a308c640cbef4bc172ab2f43f76bf0cc92ed6968ce79e7d10bc3"
HAIR_L04_SOURCE_SHA = "a4ce6bc2d152433a75b987495c1ff64f38a9e5ef9a408d7c8c1daca21a0d331a"
HAIR_L04_PRIOR_DUMP_SHA = {
    "BASELINE": "7a45c886b2c2ec78b4cc9a77675fb42d6fc8285aa51ae59bb9c7e6a2c8a4a513",
    "V1": "6fd706dd47f8f73c2f6246735f5a1fa1d4adde30b6c03df78071602cb7779689",
    "V2": "62bf131464353c7a891cb6ae1d82eb8210a18299f92e939d8d6f58c8267a2a98",
}
SHINO_SHA = "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"


def sha(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def capture(*args, cwd=None):
    return subprocess.check_output(args, cwd=cwd, text=True).strip()


def cache_values(path):
    values = {}
    for line in path.read_text().splitlines():
        match = re.match(r"^([^/:=][^:=]*):[^=]+=(.*)$", line)
        if match:
            values[match[1]] = match[2]
    return values


def verify_checkout(repo, commit, tree):
    if capture("git", "-C", str(repo), "rev-parse", "HEAD") != commit:
        raise ValueError("source commit differs; this runner never switches source")
    if capture("git", "-C", str(repo), "rev-parse", "HEAD^{tree}") != tree:
        raise ValueError("source tree differs")
    if capture("git", "-C", str(repo), "status", "--porcelain"):
        raise ValueError("checkout is dirty, including untracked files; inspect before continuing")


def directory_manifest(path):
    entries = {}
    for item in sorted(path.rglob("*")):
        if item.is_symlink():
            raise ValueError(f"fixture has a symlink; supply a materialized closure: {item}")
        if item.is_file():
            entries[item.relative_to(path).as_posix()] = sha(item)
    if not entries:
        raise ValueError(f"empty fixture directory: {path}")
    return entries


def fixtures_digest(path):
    if path.is_file():
        result = {"path": str(path), "sha256": sha(path)}
        # For an explicitly authorized isolated Project directory, descriptor
        # bytes alone cannot identify different signed bodies with the same
        # project-relative paths. Hash the complete declared directory as well.
        if path.name.endswith(".project.json"):
            files = directory_manifest(path.parent)
            result["project_directory_files"] = files
            result["project_directory_manifest_sha256"] = hashlib.sha256(
                json.dumps(files, sort_keys=True, separators=(",", ":")).encode("utf-8")
            ).hexdigest()
        return result
    if path.is_dir():
        return {"path": str(path), "files": directory_manifest(path)}
    raise ValueError(f"fixture does not exist: {path}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("workspace", type=Path)
    parser.add_argument("commit")
    parser.add_argument("tree")
    parser.add_argument("receipt", type=Path, help="new directory outside source and build; private logs may contain fixture paths")
    parser.add_argument("--group", choices=GROUPS, action="append",
                        help="repeat for selected subsets; no default implicit gate")
    parser.add_argument("--all-focused", action="store_true", help="exact union of the six named, 47-test subsets")
    parser.add_argument("--fixture", action="append", default=[], metavar="KEY=ABSOLUTE_PATH")
    parser.add_argument("--blender", type=Path, help="required explicitly for original-authoring")
    parser.add_argument("--jobs", type=int, choices=(1, 2, 3), default=3)
    parser.add_argument("--test-jobs", type=int, choices=(1, 2), default=2)
    parser.add_argument("--configure-only", action="store_true", help="verify cache, configure, test membership and receipt; do not build or execute CTest")
    parser.add_argument("--rust", action="store_true", help="locked offline Rust tests + explicit 30-second soak")
    args = parser.parse_args()
    if args.configure_only and args.rust:
        parser.error("--rust is not permitted with --configure-only")
    if not (args.group or args.all_focused) or (args.group and args.all_focused):
        parser.error("choose --group or --all-focused")
    if not all(re.fullmatch("[0-9a-f]{40}", x) for x in (args.commit, args.tree)):
        parser.error("commit and tree must be full 40-character lower-case SHA")
    if platform.system() != "Linux" or platform.machine() != "x86_64":
        parser.error("this receipt runner is validated only for cloud Linux x86_64")
    ws = args.workspace.resolve(strict=True)
    source = ws / "repo"
    build = ws / "build"
    cache = build / "CMakeCache.txt"
    if not cache.is_file():
        parser.error("bootstrap an existing configure/source cache before using disconnected runner")
    # The activation script is intentionally sourced by caller, not copied from the
    # candidate branch. Require its workspace paths to match exactly.
    if Path(os.getenv("CARGO_HOME", "")).resolve() != ws / "tools/cargo":
        parser.error("source WORKSPACE/tools/activate.sh in the calling Bash first")
    if Path(os.getenv("TMPDIR", "")).resolve() != ws / "scratch":
        parser.error("workspace scratch TMPDIR is mandatory")
    receipt = args.receipt.resolve()
    if receipt.is_relative_to(source) or receipt.is_relative_to(build):
        parser.error("receipt must not be in source or build")
    verify_checkout(source, args.commit, args.tree)
    cv = cache_values(cache)
    if Path(cv["CMAKE_HOME_DIRECTORY"]).resolve() != source / "native" or cv["CMAKE_GENERATOR"] != "Ninja":
        raise ValueError("cache belongs to a different source or generator")
    if cv["CMAKE_BUILD_TYPE"] != "Release":
        raise ValueError("verified workflow requires Release cache")
    if Path(cv["FETCHCONTENT_BASE_DIR"]).resolve() != build / "_deps":
        raise ValueError("unexpected FetchContent base directory; do not silently switch cache")
    if any(v for k, v in cv.items() if k.startswith("FETCHCONTENT_SOURCE_DIR_")):
        raise ValueError("FetchContent overrides not supported in this exact cache workflow")
    groups = sorted(BASE_GROUPS if args.all_focused else set(args.group))
    tests = sorted({PREFIX + n for g in groups for n in GROUPS[g][0].split()})
    targets = sorted({PREFIX + n for g in groups for n in GROUPS[g][1].split()})
    if "original-authoring" in groups and (source / "native/tests/native_original_full_head_expression_test.cpp").is_file():
        targets.append(PREFIX + "original_full_head_expression_test")
        targets.sort()
    required = {n for g in groups for n in GROUPS[g][2].split()}
    supplied = {}
    for pair in args.fixture:
        key, sep, value = pair.partition("=")
        if not sep or key not in KNOWN_INPUTS or key in supplied or not Path(value).is_absolute():
            raise ValueError(f"invalid fixture argument: {pair}")
        supplied[key] = Path(value).resolve(strict=True)
    if set(supplied) != required:
        raise ValueError(f"explicit fixture mismatch: missing={sorted(required-set(supplied))}, unused={sorted(set(supplied)-required)}")
    if bool({"original-authoring", "skin-known-rejections", "presented-body", "hair-l04-pose-audit", "hair-f02-pose-audit"} & set(groups)) != bool(args.blender):
        raise ValueError("supply --blender exactly when selecting an authoring/skin/hair Blender gate")
    if args.blender and (not args.blender.resolve(strict=True).is_file() or not os.access(args.blender, os.X_OK)):
        raise ValueError("missing or nonexecutable Blender")
    before = {k: fixtures_digest(p) for k, p in supplied.items()}
    if "SHINO_VRM" in before and before["SHINO_VRM"].get("sha256") != SHINO_SHA:
        raise ValueError("compatibility Shino fixture hash mismatch")

    if {"hair-l04-pose-audit", "hair-f02-pose-audit"} & set(groups):
        pinned = {"HAIR_L04_ROOT_MAP": HAIR_L04_ROOT_MAP_SHA,
                  "HAIR_L04_SOURCE_GLB": HAIR_L04_SOURCE_SHA,
                  **{f"HAIR_L04_PRIOR_{v}_DUMP": digest for v, digest in HAIR_L04_PRIOR_DUMP_SHA.items()}}
        if "hair-f02-pose-audit" in groups:
            pinned.update(HAIR_F02_ROOT_MAP=HAIR_F02_ROOT_MAP_SHA, HAIR_F02_SOURCE_GLB=HAIR_F02_SOURCE_SHA)
        for key, digest in pinned.items():
            if before[key].get("sha256") != digest:
                raise ValueError(f"exact reviewed L04 fixture hash mismatch: {key}")
    if "unsigned-fullrun-ozz" in groups and (
            before["FULLRUN_PROBE_REVIEW"].get("sha256") != FULLRUN_REVIEW_SHA or
            before["FULLRUN_PROBE_REFERENCE"].get("sha256") != FULLRUN_REFERENCE_SHA):
        raise ValueError("exact reviewed fullrun source/oracle hash mismatch")
    if "npr-stage-review" in groups:
        for key,digest in {
            "NPR_STAGE_PROJECT":"ac77363e9715d8567b04347bcb845562271e5571fab6bea5673b3f9d9831b6ac",
            "NPR_STAGE_NEGATIVE_PROJECT":"bdadba7124a0b970f16820f65726d1d5d0fc99e79acbc816495316de7823a623",
            "NPR_STAGE_CLASSIC_PROJECT":"78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6",
        }.items():
            if before[key].get("sha256")!=digest:
                raise ValueError(f"exact signed NPR stage fixture hash mismatch: {key}")
    for key,digest in {
        "NPR_WINDOW_TAGGED_PROJECT":"2734495b7cddec5f65d954ffd2c29dc1615c036aae1b9af27d8d42bc6bd72eab",
        "MOTION_AUDITION_FILE":"602cdac41e84d1a0fb52407746c77ccdd057bd61fdbbcface13d4ccd9cf5b7d7",
        "MOTION_AUDITION_STATIC_ASSET":"66385a798e2fe46fa535981d2a0c154e1b2f2dd6b7f92779ab84f2f15f718d15",
        "MOTION_AUDITION_PROJECT":"78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6",
    }.items():
        if key in before and before[key].get("sha256")!=digest:
            raise ValueError(f"exact verified new native fixture hash mismatch: {key}")
    if "artist-detail-technical" in groups:
        guide=json.loads(supplied["NPR_HAIR_DIAGNOSTIC_RECEIPT"].read_text())
        assert before["NPR_HAIR_DIAGNOSTIC_GUIDE"]["sha256"]=="497701426495d9e5348983c096e1efc1c7c19450d6c9eff34afde00f66fcd422"
        assert before["NPR_HAIR_DIAGNOSTIC_RECEIPT"]["sha256"]=="1fe9ccbe4b61850930ef497ee8abab917882c55a1d421a7046975694c1491f14"
        assert guide["guide_sha256"]==before["NPR_HAIR_DIAGNOSTIC_GUIDE"]["sha256"] and guide["source_glb_sha256"]=="2a9d1838b8269bb9aa8ef33181e9fa2e9188e13033ddbe27732466512bde94b2"
        assert guide["signed_runtime_material"] is False and guide["native_admission"] is False and guide["artist_acceptance"] is False
    receipt.mkdir(parents=True, exist_ok=False)
    os.chmod(receipt, 0o700)
    result = {"commit": args.commit, "tree": args.tree, "groups": groups,
              "selected_tests": tests, "targets": targets, "fixtures_before": before,
              "direct_diagnostics_selected": (["L04-baseline", "L04-v1", "L04-v2"] if "hair-l04-pose-audit" in groups else []) +
                                             (["F02-baseline", "F02-v1", "F02-v2"] if "hair-f02-pose-audit" in groups else []) +
                                             (["primary-character-revision-CPU"] if "primary-character-revision" in groups else []) +
                                             (["reviewed-rolling-old-Move-classified"] if "reviewed-rolling-sole" in groups else []) +
                                             (["unsigned-fullrun-ozz"] if "unsigned-fullrun-ozz" in groups else []) +
                                             (["garment-draft-review"] if "garment-draft-review" in groups else []) +
                                             (["classic-npr-stage-real"] if "npr-stage-review" in groups else []),
              "jobs": args.jobs, "test_jobs": args.test_jobs, "configure_only": args.configure_only,
              "commands": [], "outcome": "incomplete"}
    def write_receipt():
        (receipt / "receipt.json").write_text(json.dumps(result, indent=2, sort_keys=True) + "\n")
    def run(name, command):
        log = receipt / f"{name}.log"
        with log.open("w") as output:
            code = subprocess.run(command, cwd=ws, stdout=output, stderr=subprocess.STDOUT,
                                  check=False, env=env).returncode
        result["commands"].append({"name": name, "argv": command, "exit": code, "log_sha256": sha(log)})
        write_receipt()
        return code

    env = os.environ.copy()
    runtime = ws / "scratch/runtime"
    runtime.mkdir(exist_ok=True)
    os.chmod(runtime, 0o700)
    env.update(XDG_RUNTIME_DIR=str(runtime), LP_NUM_THREADS="2")
    env.pop("DISPLAY", None)
    env.pop("WAYLAND_DISPLAY", None)
    try:
        result["toolchain"] = {tool: {"path": shutil.which(tool), "version": capture(tool, "--version")}
                               for tool in ("cmake", "ctest", "ninja", "c++", "gcc", "rustc", "cargo", "python3")}
        result["toolchain"]["platform"] = platform.platform()
        if args.blender:
            result["toolchain"]["blender"] = {"path": str(args.blender.resolve()),
                                               "version": capture(str(args.blender), "--version")}
        locks = (source / "native/dependencies.lock.json", source / "runtime/door_core/Cargo.lock",
                 source / "tools/cloud-bootstrap/debian-packages.sha256", ws / "tools/activate.sh")
        result["lock_sha256"] = {str(p): sha(p) for p in locks}
        # Verify actual pinned cache checkouts before fully disconnected CMake.
        deps = {d["name"]: d["commit"] for d in json.loads(locks[0].read_text())["dependencies"] if "commit" in d}
        result["dependencies"] = {}
        for key, name in DEP_NAMES.items():
            checkout = build / "_deps" / f"{key}-src"
            if not (checkout / ".git").exists():
                raise ValueError(f"dependency cache absent: {checkout}")
            actual = capture("git", "-C", str(checkout), "rev-parse", "HEAD")
            if actual != deps[name] or capture("git", "-C", str(checkout), "status", "--porcelain"):
                raise ValueError(f"pinned dependency dirty or mismatched: {name}")
            result["dependencies"][name] = actual
        fixture_flags = [f"-D{FIXTURE_PREFIX}{k}={supplied.get(k, '')}" for k in sorted(KNOWN_INPUTS) if not k.startswith(("HAIR_", "FULLRUN_PROBE_", "NPR_STAGE_", "NPR_WINDOW_", "NPR_HAIR_", "COMPOSED_ORIGINAL_", "MOTION_AUDITION_STATIC_ASSET"))]
        fixture_flags += [
            f"-DFATE_NATIVE_NPR_STAGE_PROJECT={supplied.get('NPR_STAGE_PROJECT','')}",
            f"-DFATE_NATIVE_NPR_STAGE_NEGATIVE_PROJECT={supplied.get('NPR_STAGE_NEGATIVE_PROJECT','')}",
            "-DFATE_NATIVE_NPR_STAGE_REQUIRE_OBSERVED=actor-outline;independent-actor-key" if "npr-stage-review" in groups
            else "-DFATE_NATIVE_NPR_STAGE_REQUIRE_OBSERVED=",
        ]
        fixture_flags += [
            f"-DFATE_NATIVE_NPR_HAIR_DIAGNOSTIC_GUIDE={supplied.get('NPR_HAIR_DIAGNOSTIC_GUIDE','')}",
            f"-DFATE_NATIVE_NPR_WINDOW_TAGGED_PROJECT={supplied.get('NPR_WINDOW_TAGGED_PROJECT','')}",
            f"-DFATE_NATIVE_COMPOSED_ORIGINAL_PRIMARY={supplied.get('COMPOSED_ORIGINAL_PRIMARY','')}",
            f"-DFATE_NATIVE_COMPOSED_ORIGINAL_PEER={supplied.get('COMPOSED_ORIGINAL_PEER','')}",
        ]
        if "motion-audition-ui" in groups:
            static_at=supplied["MOTION_AUDITION_STATIC_ASSET"].relative_to(supplied["MOTION_AUDITION_PROJECT"].parent)
            fixture_flags += [f"-DFATE_NATIVE_TEST_MOTION_AUDITION_STATIC_ASSET={static_at.as_posix()}"]
        else:
            fixture_flags += ["-DFATE_NATIVE_TEST_MOTION_AUDITION_STATIC_ASSET="]
        fixture_flags += [f"-D{FIXTURE_PREFIX}STUDIO_BUNDLE_KERNEL={build / 'fate_world_kernel' if 'original-authoring' in groups else ''}"]
        if args.blender:
            fixture_flags.append(f"-DFATE_NATIVE_DCC_BLENDER={args.blender.resolve()}")
        if "skin-known-rejections" in groups:
            fixture_flags.extend(["-DFATE_NATIVE_TEST_ORIGINAL_SKIN_GATE=ON",
                                  "-DFATE_NATIVE_TEST_ORIGINAL_SKIN_KNOWN_REJECTIONS=ON",
                                  f"-DFATE_NATIVE_TEST_ORIGINAL_SKIN_BLENDER={args.blender.resolve()}"])
        else:
            fixture_flags.extend(["-DFATE_NATIVE_TEST_ORIGINAL_SKIN_GATE=OFF",
                                  "-DFATE_NATIVE_TEST_ORIGINAL_SKIN_KNOWN_REJECTIONS=OFF"])
        if "presented-body" in groups:
            fixture_flags += ["-DFATE_NATIVE_TEST_PRESENTED_BODY_GATE=ON",
                              f"-DFATE_NATIVE_TEST_ORIGINAL_SKIN_BLENDER={args.blender.resolve()}"]
        else:
            fixture_flags += ["-DFATE_NATIVE_TEST_PRESENTED_BODY_GATE=OFF"]
        fixture_flags += ["-DFATE_NATIVE_BUILD_L04_HAIR_POSE_AUDIT=ON" if {"hair-l04-pose-audit", "hair-f02-pose-audit"} & set(groups)
                          else "-DFATE_NATIVE_BUILD_L04_HAIR_POSE_AUDIT=OFF"]
        fixture_flags += ["-DFATE_NATIVE_BUILD_PRIMARY_CHARACTER_REVISION_TEST=ON" if "primary-character-revision" in groups
                          else "-DFATE_NATIVE_BUILD_PRIMARY_CHARACTER_REVISION_TEST=OFF"]
        fixture_flags += ["-DFATE_NATIVE_BUILD_FULLRUN_OZZ_PROBE=ON" if "unsigned-fullrun-ozz" in groups
                          else "-DFATE_NATIVE_BUILD_FULLRUN_OZZ_PROBE=OFF",
                          "-DFATE_NATIVE_BUILD_GARMENT_DRAFT_REVIEW=ON" if "garment-draft-review" in groups
                          else "-DFATE_NATIVE_BUILD_GARMENT_DRAFT_REVIEW=OFF"]
        code = run("configure", ["cmake", "-S", str(source / "native"), "-B", str(build),
                                  "-DFETCHCONTENT_UPDATES_DISCONNECTED=ON", "-DFETCHCONTENT_FULLY_DISCONNECTED=ON",
                                  "-DFATE_NATIVE_TEST_VULKAN_OFFSCREEN=ON", *fixture_flags])
        if code:
            return code
        result["cache_sha256"] = sha(cache)
        # Verify named targets without triggering any build or stale binaries.
        ninja_targets = subprocess.check_output(["ninja", "-C", str(build), "-t", "targets", "all"],
                                                cwd=ws, env=env, text=True)
        (receipt / "ninja-targets.txt").write_text(ninja_targets)
        known_targets = {line.split(":", 1)[0] for line in ninja_targets.splitlines() if ":" in line}
        result["missing_targets"] = sorted(set(targets) - known_targets)
        if result["missing_targets"]:
            raise ValueError(f"selected targets not generated: {result['missing_targets']}")
        listing = subprocess.check_output(["ctest", "--test-dir", str(build), "--show-only=json-v1"],
                                          cwd=ws, env=env, text=True)
        (receipt / "ctest-list.json").write_text(listing)
        registered = {test["name"]: test for test in json.loads(listing)["tests"]}
        missing = sorted(set(tests) - registered.keys())
        result["registered_count"] = len(registered)
        result["unselected_registered"] = sorted(registered.keys() - set(tests))
        result["missing_tests"] = missing
        write_receipt()
        if missing:
            raise ValueError(f"selected tests not registered: {missing}")
        selected_file = receipt / "selected-tests.txt"
        selected_file.write_text("\n".join(tests) + "\n")
        if args.configure_only:
            verify_checkout(source, args.commit, args.tree)
            result["fixtures_after_configure"] = {k: fixtures_digest(p) for k, p in supplied.items()}
            if result["fixtures_after_configure"] != before:
                raise ValueError("explicit fixture bytes changed during configure")
            result["outcome"] = "configured-only-no-execution"
            return 0

        code = run("build", ["cmake", "--build", str(build), "--target", *targets,
                             "--parallel", str(args.jobs)])
        if code:
            return code
        # Only hash actually expected target executables, not stale unselected ones.
        artifacts = {n: sha(build / n) for n in targets}
        for name in ("fate_world_kernel", "stage_native_project.py", "_deps/bgfx_cmake-build/cmake/bgfx/shaderc"):
            if (build / name).is_file():
                artifacts[name] = sha(build / name)
        shaderc = cache_values(cache).get("FATE_NATIVE_HOST_SHADERC", "")
        if shaderc:
            host = Path(shaderc)
            artifacts["explicit_host_shaderc"] = sha(host)
            if artifacts["explicit_host_shaderc"] != cache_values(cache)["FATE_NATIVE_HOST_SHADERC_SHA256"].lower():
                raise ValueError("explicit shaderc hash changed")
        result["artifact_sha256"] = artifacts
        if "fate_native_player" in targets:
            symbols = capture("nm", "-C", str(build / "fate_native_player"))
            if re.search(r"NativeEditSession|NativeEditorWorkspace|ImGui::|CaptureNative|InspectNativeCookedAsset|DrawCookedAssetInspector|NativeMotionAudition|NativeTransitionPreview", symbols):
                raise ValueError("shipping player contains forbidden editor/authoring/capture symbols")
            result["player_symbol_boundary"] = "passed"
        write_receipt()

        pre_ctest_code = 0
        if "primary-character-revision" in groups:
            # Stage an isolated writable clone; never directly mutate either
            # explicit original Project. The negative peer/Brick/policy tests
            # intentionally modify only the fresh clone.
            clone = receipt / "primary-revision-clone"
            rc = run("primary-revision-stage", [sys.executable, "-B",
                str(source / "native/tests/stage_primary_character_revision_test.py"),
                str(supplied["PRIMARY_REVISION_UI_BASELINE"]), str(supplied["PRIMARY_REVISION_UI_CANDIDATE"]), str(clone)])
            primary = {"stage_exit": rc}
            pre_ctest_code = rc or pre_ctest_code
            if rc == 0:
                primary["clone_before"] = directory_manifest(clone)
                project_name = supplied["PRIMARY_REVISION_UI_BASELINE"].name
                initial_project = json.loads((clone / project_name).read_bytes())
                initial_brick = json.loads((clone / "brick-revision.project.json").read_bytes())
                rc = run("primary-revision-cpu", [str(build / "fate_native_primary_character_revision_test"),
                        str(clone / project_name), "reviewed-character-revision/character.asset.json"])
                primary["native_exit"] = rc
                primary["clone_after"] = directory_manifest(clone)
                pre_ctest_code = rc or pre_ctest_code
                if rc == 0:
                    try:
                        primary["clone_delta_guard"] = verify_primary_revision_clone(clone, project_name,
                            primary["clone_before"], primary["clone_after"], initial_project, initial_brick)
                    except ValueError as exc:
                        primary["clone_delta_guard_error"] = str(exc)
                        pre_ctest_code = 2
            result["primary_revision_direct"] = primary
            write_receipt()
        if "unsigned-fullrun-ozz" in groups:
            rc = run("unsigned-fullrun-ozz", [str(build / "fate_native_reviewed_fullrun_ozz_probe"),
                     str(supplied["FULLRUN_PROBE_PROJECT"]), str(supplied["FULLRUN_PROBE_REVIEW"]),
                     str(supplied["FULLRUN_PROBE_REFERENCE"])])
            pre_ctest_code = rc or pre_ctest_code
            probe_log = receipt / "unsigned-fullrun-ozz.log"
            probe = {"exit": rc, "log_sha256": sha(probe_log)}
            if rc == 0:
                probe["actual"] = json.loads(probe_log.read_text())
                if probe["actual"].get("pass") is not True or probe["actual"].get("malformed_native_decoder_negatives_rejected") != 5:
                    pre_ctest_code = 2
            result["unsigned_fullrun_ozz_direct"] = probe
            write_receipt()

        if "garment-draft-review" in groups:
            root = receipt / "garment-draft"
            root.mkdir()
            generator = build / "fate_native_original_garment_draft_fixture"
            binary = build / "fate_native_reviewed_garment_draft"
            project = supplied["GARMENT_DRAFT_PROJECT"]
            wrapper = source / "native/authoring/character/review_original_garment_draft.py"
            draft = root / "periodic.json"
            rc = run("garment-draft-generate", [str(generator), str(project)])
            garment = {"generate_exit": rc}
            pre_ctest_code = rc or pre_ctest_code
            if rc == 0:
                shutil.copyfile(receipt / "garment-draft-generate.log", draft)
                cage = json.loads(draft.read_bytes())
                if not (len(cage["vertices"]) == 168 and len(cage["triangles"]) == 864 and
                        len(cage["pins"]) == 24 and cage["periodic_grid"] == [7, 24]):
                    raise ValueError("actual generated original cage topology/cardinality changed")
                garment["draft_sha256"] = sha(draft)
                garment["cage_vertices"] = len(cage["vertices"])
                garment["cage_triangles"] = len(cage["triangles"]) // 3
                garment["cage_pins"] = len(cage["pins"])
                def review_stage(name, candidate, expected):
                    proof = root / f"{name}-receipt.json"
                    status = run(f"garment-draft-{name}", [sys.executable, "-B", str(wrapper),
                        "--binary", str(binary), "--binary-sha256", artifacts["fate_native_reviewed_garment_draft"],
                        "--project", str(project), "--draft", str(candidate), "--draft-sha256", expected,
                        "--slot", "Fate_Original_Pleated_Skirt", "--receipt", str(proof)])
                    evidence = json.loads(proof.read_bytes()) if proof.is_file() else None
                    return {"exit": status, "receipt_sha256": sha(proof) if evidence is not None else None,
                            "actual": evidence}
                def valid_dry_run(proof):
                    return bool(proof and proof.get("original_inventory_unchanged") is True and
                                proof.get("clone_inventory_unchanged") is True and
                                proof.get("published") is False and proof.get("automatic_signing") is False and
                                proof.get("visual_accepted") is False)
                positive = review_stage("positive", draft, sha(draft))
                d = positive["actual"]
                positive_pass = positive["exit"] == 0 and valid_dry_run(d) and d.get("strict_physical_pass") is True
                if positive_pass:
                    lines = d["native_stdout"].splitlines()
                    header = lines.index("frame,steps,published,speed,grounded,pin,cage,mapped,axis_clearance,move,initial_pairs,residual")
                    rows = list(csv.DictReader(lines[header:header+169]))
                    positive_pass = (len(rows) == 168 and
                        all(int(row["frame"]) == i and int(row["steps"]) == 2*(i+1) and int(row["residual"]) == 0 and
                            float(row["pin"]) < .002 and float(row["cage"]) < .5 and float(row["mapped"]) < .5 and
                            float(row["axis_clearance"]) > -.04 and float(row["move"]) < .5 for i,row in enumerate(rows))
                        and 32 <= sum(int(row["published"]) for row in rows) <= 35)
                    garment["strict_summary"] = next(line for line in lines if line.startswith("SUMMARY "))
                garment["positive"] = positive
                garment["positive_pass"] = bool(positive_pass)
                if not positive_pass:
                    pre_ctest_code = 2
                negatives = {}
                for title, mutate, message in (
                    ("pin", lambda x:x["pins"][0][1][0].__setitem__(0,999999999), "pin source or weight is invalid"),
                    ("triangle", lambda x:x["triangles"].__setitem__(0,len(x["vertices"])), "triangle index outside cage")):
                    bad = json.loads(draft.read_bytes())
                    mutate(bad)
                    path = root / f"{title}.json"
                    path.write_text(json.dumps(bad)+"\n")
                    negative = review_stage(title, path, sha(path))
                    proof = negative["actual"]
                    negative["expected_rejection_verified"] = bool(negative["exit"] != 0 and valid_dry_run(proof) and
                        proof.get("strict_physical_pass") is False and message in proof.get("native_stderr",""))
                    negatives[title] = negative
                malformed = root / "malformed.json"
                malformed.write_text('{"vertices":[')
                negative = review_stage("malformed", malformed, sha(malformed))
                proof = negative["actual"]
                negative["expected_rejection_verified"] = bool(negative["exit"] != 0 and valid_dry_run(proof) and
                    proof.get("strict_physical_pass") is False and "parse error" in proof.get("native_stderr",""))
                negatives["malformed"] = negative
                wrong = review_stage("wrong-digest", draft, "0"*64)
                wrong["expected_rejection_verified"] = (wrong["exit"] != 0 and wrong["actual"] is None and
                    "draft SHA256 mismatch" in (receipt/"garment-draft-wrong-digest.log").read_text())
                negatives["wrong-digest"] = wrong
                garment["expected_negatives"] = negatives
                garment["all_expected_negatives_verified"] = all(v["expected_rejection_verified"] for v in negatives.values())
                if not garment["all_expected_negatives_verified"]:
                    pre_ctest_code = 2
            result["garment_draft_direct"] = garment
            write_receipt()
        statuses = {}
        code = pre_ctest_code
        if tests:
            junit = receipt / "ctest-junit.xml"
            code = run("ctest", ["ctest", "--test-dir", str(build), "--tests-from-file", str(selected_file),
                                 "--output-on-failure", "--output-junit", str(junit),
                                 "--parallel", str(args.test_jobs)])
            last = build / "Testing/Temporary/LastTest.log"
            if last.exists():
                shutil.copyfile(last, receipt / "ctest-verbose.log")
            if not junit.is_file():
                raise ValueError("CTest produced no JUnit receipt")
            cases = list(ET.parse(junit).getroot().iter("testcase"))
            names = collections.Counter(case.attrib["name"] for case in cases)
            if names != collections.Counter(tests):
                raise ValueError("JUnit actual test membership differs from selection")
            statuses = {}
            for case in cases:
                if case.find("failure") is not None or case.find("error") is not None or case.get("status") == "fail":
                    status = "failed"
                elif case.find("skipped") is not None or case.get("status") in ("notrun", "disabled"):
                    status = "not-run"
                else:
                    status = "passed"
                statuses[case.attrib["name"]] = status
            result["ctest_status"] = statuses
            result["ctest_counts"] = dict(collections.Counter(statuses.values()))
            result["ctest_exit"] = code
            code = code or pre_ctest_code
        else:
            result["ctest_status"] = {}
            result["ctest_counts"] = {}
            result["ctest_exit"] = None

        if "npr-stage-review" in groups:
            out=receipt / "classic-npr-stage"
            rc=run("classic-npr-stage-real",[sys.executable,"-B",
                str(source/"native/tests/native_npr_stage_review_test.py"),str(build/"fate_native_room"),
                str(supplied["NPR_STAGE_CLASSIC_PROJECT"]),str(out),
                "--require-observed","actor-outline","independent-actor-key",
                "--require-inactive","eye-detail","hair-detail","face-detail","independent-face-key"])
            code=rc or code
            stage_receipt=out/"npr-stage-review.json"
            result["classic_npr_stage_direct"]={"exit":rc,"report_sha256":sha(stage_receipt) if stage_receipt.is_file() else None,
                "output_sha256":{p.name:sha(p) for p in sorted(out.iterdir()) if p.is_file()} if out.is_dir() else {}}
            write_receipt()
        if "reviewed-rolling-sole" in groups:
            # Independent classified old-Move runtime diagnostic: it is not
            # a green CTest. Exit 1 is measured contact rejection; exit 2 is
            # structural/native failure. Keep the evidence and propagate rc.
            staged = receipt / "reviewed-rolling-staged"
            rc = run("reviewed-rolling-stage", [sys.executable, "-B",
                     str(source / "native/tests/stage_reviewed_rolling_sole_diagnostic.py"),
                     str(supplied["REVIEWED_PIVOT_PROJECT"]), str(staged)])
            rolling = {"stage_exit": rc}
            code = rc or code
            if rc == 0:
                out = receipt / "reviewed-rolling-execution"
                rc = run("reviewed-rolling-execution", [sys.executable, "-B",
                    str(source / "native/tests/run_reviewed_rolling_sole_diagnostic.py"),
                    str(build / "fate_native_room"), str(build / "fate_native_player"),
                    str(staged), str(receipt / "reviewed-rolling-stage.log"), str(out),
                    "--editor-sha256", artifacts["fate_native_room"],
                    "--player-sha256", artifacts["fate_native_player"],
                    "--kernel-sha256", artifacts["fate_world_kernel"]])
                rolling["execution_exit"] = rc
                code = rc or code
                classified = out / "execution-receipt.json"
                if classified.is_file():
                    rolling["classified_receipt_sha256"] = sha(classified)
                    rolling["classified_result"] = json.loads(classified.read_text())
                else:
                    rolling["classified_result"] = None
                    code = code or 2
            result["reviewed_rolling_sole_direct"] = rolling
            write_receipt()
        if args.rust:
            env["CARGO_TARGET_DIR"] = str(ws / "rust-test")
            rust = ["cargo", "test", "--locked", "--offline", "--manifest-path",
                    str(source / "runtime/door_core/Cargo.toml"), "--jobs", "1"]
            code = run("rust-test", rust) or code
            env["DOOR_SOAK_SECONDS"] = "30"
            code = run("rust-soak", rust + ["door_runtime_stability_soak_entry", "--", "--ignored"]) or code
        if "hair-l04-pose-audit" in groups:
            # CMake only exposes a native dump target, no CTest registration.
            # Keep actual pure Ozz/independent BVH commands in a separate receipt
            # so they never inflate the selected CTest count or admit visual art.
            audit_dir = source / "native/authoring/character"
            reports = {}
            for variant in ("BASELINE", "V1", "V2"):
                root = receipt / f"hair-l04-{variant.lower()}"
                root.mkdir()
                pose = root / "native-pose.json"
                contact = root / "contact.json"
                preserve = root / "body-preservation.json"
                commands = (
                    ("dump", [str(build / "fate_native_original_hair_l04_pose_dump"),
                              str(supplied[f"HAIR_L04_PRIOR_{variant}_PROJECT"]),
                              str(supplied[f"HAIR_L04_{variant}_PROJECT"]),
                              str(supplied["HAIR_L04_SOURCE_GLB"]), str(pose)]),
                    ("contact", [str(args.blender.resolve()), "-b", "--disable-autoexec", "-t", "1",
                                 "--python-exit-code", "2", "--python", str(audit_dir / "audit_native_hair_l04_pose.py"),
                                 "--", str(pose), str(supplied["HAIR_L04_ROOT_MAP"]),
                                 HAIR_L04_ROOT_MAP_SHA, str(contact)]),
                    ("body-preservation", [sys.executable, "-B", str(audit_dir / "verify_hair_l04_preserved_native_body.py"),
                                           str(supplied[f"HAIR_L04_PRIOR_{variant}_DUMP"]), str(pose), str(preserve)]),
                )
                steps = {}
                for stage, command in commands:
                    rc = run(f"hair-l04-{variant.lower()}-{stage}", command)
                    steps[stage] = rc
                    code = rc or code
                    if rc and stage == "dump":
                        break
                    # Preserve independent body evidence even when contact fails.
                files = {path.name: sha(path) for path in (pose, contact, preserve) if path.is_file()}
                reports[variant.lower()] = {"steps": steps, "output_sha256": files,
                                             "passed": len(steps) == 3 and all(v == 0 for v in steps.values()) and len(files) == 3}
                if not reports[variant.lower()]["passed"]:
                    code = code or 2
            result["hair_l04_direct_diagnostics"] = reports
            write_receipt()
        if "hair-f02-pose-audit" in groups:
            # Reuse one exact native dump for both independent root policies;
            # execute both contact checks and body preservation, even if one
            # contact fails. No CTest inflation or visual approval.
            audit_dir = source / "native/authoring/character"
            reports = {}
            for variant in ("BASELINE", "V1", "V2"):
                root = receipt / f"hair-f02-{variant.lower()}"
                root.mkdir()
                pose = root / "native-pose.json"
                wrap = root / "wrap-contact.json"
                fringe = root / "fringe-contact.json"
                preserve = root / "body-preservation.json"
                blender = [str(args.blender.resolve()), "-b", "--disable-autoexec", "-t", "1",
                           "--python-exit-code", "2", "--python", str(audit_dir / "audit_native_hair_l04_pose.py"),
                           "--", str(pose)]
                commands = (
                    ("dump", [str(build / "fate_native_original_hair_l04_pose_dump"),
                              str(supplied[f"HAIR_L04_{variant}_PROJECT"]),
                              str(supplied[f"HAIR_F02_{variant}_PROJECT"]),
                              str(supplied["HAIR_F02_SOURCE_GLB"]), str(pose),
                              "--fringe", str(supplied["HAIR_L04_SOURCE_GLB"])]),
                    ("wrap-contact", blender + [str(supplied["HAIR_L04_ROOT_MAP"]), HAIR_L04_ROOT_MAP_SHA, str(wrap)]),
                    ("fringe-contact", blender + [str(supplied["HAIR_F02_ROOT_MAP"]), HAIR_F02_ROOT_MAP_SHA, str(fringe), "--fringe"]),
                    ("body-preservation", [sys.executable, "-B", str(audit_dir / "verify_hair_l04_preserved_native_body.py"),
                                           str(supplied[f"HAIR_L04_PRIOR_{variant}_DUMP"]), str(pose), str(preserve)]),
                )
                steps = {}
                for stage, command in commands:
                    rc = run(f"hair-f02-{variant.lower()}-{stage}", command)
                    steps[stage] = rc
                    code = rc or code
                    if rc and stage == "dump":
                        break
                files = {path.name: sha(path) for path in (pose, wrap, fringe, preserve) if path.is_file()}
                reports[variant.lower()] = {"steps": steps, "output_sha256": files,
                                             "passed": len(steps) == 4 and all(v == 0 for v in steps.values()) and len(files) == 4}
                if not reports[variant.lower()]["passed"]:
                    code = code or 2
            result["hair_f02_direct_diagnostics"] = reports
            write_receipt()
        if any(s != "passed" for s in statuses.values()):
            code = code or 8
        result["fixtures_after"] = {k: fixtures_digest(p) for k, p in supplied.items()}
        if result["fixtures_after"] != before:
            raise ValueError("explicit input fixture bytes changed")
        if capture("git", "-C", str(source), "diff", "HEAD", "--name-only"):
            raise ValueError("tracked source changed during acceptance")
        result["source_untracked_after"] = capture("git", "-C", str(source), "status", "--porcelain")
        # Blender's embedded Python may emit untracked .pyc; never delete them here.
        if code:
            result["outcome"] = "failed"
        else:
            result["outcome"] = "selected-technical-tests-passed"
        return code
    except Exception as exc:
        result["outcome"] = "failed"
        result["error"] = str(exc)
        print(f"Acceptance stopped: {exc}", file=sys.stderr)
        return 2
    finally:
        if result["outcome"] == "incomplete":
            result["outcome"] = "failed-or-interrupted"
        write_receipt()
        print(f"Receipt: {receipt / 'receipt.json'}")


if __name__ == "__main__":
    raise SystemExit(main())
