#!/usr/bin/env python3
"""Execute exactly a previously verified configure-only selection, without optional directs."""
import argparse
import collections
import hashlib
import json
import os
from pathlib import Path
import re
import runpy
import shutil
import signal
import subprocess
import sys
import time
import xml.etree.ElementTree as ET

FLOOR = 2**31


def sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("workspace", type=Path)
    ap.add_argument("configure_receipt", type=Path, help="directory from configure-only runner")
    ap.add_argument("previous_receipt", type=Path, help="previous immutable integrated receipt JSON")
    ap.add_argument("previous_archive", type=Path, help="immutable previously verified artifact directory")
    ap.add_argument("--previous-archive-representation", type=Path, help="optional exact segmented representation; never restores or retires paths")
    ap.add_argument("receipt", type=Path, help="new private result directory")
    ap.add_argument("--jobs", type=int, choices=(1, 2), default=2)
    args = ap.parse_args()
    ws = args.workspace.resolve(strict=True)
    source, build = ws / "repo", ws / "build"
    confdir = args.configure_receipt.resolve(strict=True)
    olddir = args.previous_archive.resolve(strict=True)
    out = args.receipt.resolve()
    assert not out.exists() and not any(out.is_relative_to(p) for p in (source, build, olddir))
    assert Path(os.environ["TMPDIR"]).resolve() == ws / "scratch"
    assert Path(os.environ["CARGO_HOME"]).resolve() == ws / "tools/cargo"
    conf = json.loads((confdir / "receipt.json").read_text())
    old = json.loads(args.previous_receipt.read_text())
    assert conf["outcome"] == "configured-only-no-execution" and conf["configure_only"]
    assert not conf["missing_tests"] and not conf["missing_targets"]
    assert conf["fixtures_before"] == conf["fixtures_after_configure"] == old["fixtures_before"]
    assert conf["dependencies"] == old["dependencies"] and conf["lock_sha256"] == old["lock_sha256"]
    tests, targets = conf["selected_tests"], conf["targets"]
    assert len(tests) == len(set(tests)) and len(targets) == len(set(targets)) and tests and targets
    env = os.environ.copy()
    env.update(XDG_RUNTIME_DIR=str(ws / "scratch/runtime"), LP_NUM_THREADS="2")
    env.pop("DISPLAY", None)
    env.pop("WAYLAND_DISPLAY", None)
    runner = source / "tools/cloud-bootstrap/run-integrated.py"
    sys.path.insert(0, str(runner.parent))
    fingerprint = runpy.run_path(str(runner))["fixtures_digest"]

    def free():
        v = os.statvfs(ws)
        return v.f_bavail * v.f_frsize

    def git(*command):
        return subprocess.check_output(["git", "-C", str(source), *command], text=True).strip()

    def source_exact():
        return (git("rev-parse", "HEAD") == conf["commit"] and
                git("rev-parse", "HEAD^{tree}") == conf["tree"] and
                not git("status", "--porcelain", "--untracked-files=no"))

    def fixtures_exact():
        return {k: fingerprint(Path(v["path"])) for k, v in conf["fixtures_before"].items()} == conf["fixtures_before"]

    def old_exact():
        if args.previous_archive_representation is not None:
            from verify_segmented_archive import verify_archive
            verify_archive(olddir, args.previous_archive_representation, old["artifact_sha256"])
            return True
        return all(sha(olddir / name) == digest for name, digest in old["artifact_sha256"].items())

    def artifacts_exact(artifacts):
        return all(sha(build / name) == digest for name, digest in artifacts.items())

    assert source_exact() and not git("status", "--porcelain") and fixtures_exact() and old_exact()
    assert artifacts_exact(old["artifact_sha256"]), "configure-only phase must not replace old live binaries"
    assert free() > FLOOR + 32 * 1024**2
    out.mkdir(parents=True)
    result = {"commit": conf["commit"], "tree": conf["tree"],
              "configure_receipt_sha256": sha(confdir / "receipt.json"),
              "runner_sha256": sha(runner), "old_receipt_sha256": sha(args.previous_receipt),
              "selected_tests": tests, "targets": targets, "fixture_count": len(conf["fixtures_before"]),
              "actual_build_jobs": args.jobs, "actual_ctest_jobs": 1, "floor_bytes": FLOOR,
              "explicit_optional_direct_deferred": conf.get("direct_diagnostics_selected", []) + ["separate Rust tests and soak"],
              "selected_ctests_not_omitted": True, "outcome": "build-running"}

    def write():
        (out / "phase-receipt.json").write_text(json.dumps(result, indent=2, sort_keys=True) + "\n")

    def run(stage, cmd):
        result[stage + "_argv"] = cmd
        result[stage + "_free_before"] = free()
        if free() <= FLOOR + 32 * 1024**2:
            result[stage + "_disk_guard_stop"] = True
            write()
            return 2
        low = free()
        guard = False
        log = out / (stage + ".log")
        write()
        with log.open("w") as stream:
            proc = subprocess.Popen(cmd, cwd=ws, env=env, stdout=stream, stderr=subprocess.STDOUT,
                                    start_new_session=True)
            while proc.poll() is None:
                time.sleep(2)
                low = min(low, free())
                if free() <= FLOOR + 8 * 1024**2:
                    guard = True
                    os.killpg(proc.pid, signal.SIGTERM)
                    break
            rc = proc.wait()
        result.update({stage + "_exit": rc, stage + "_disk_guard_stop": guard,
                       stage + "_min_free": low, stage + "_free_after": free(),
                       stage + "_log_sha256": sha(log)})
        write()
        return 2 if guard or rc < 0 else rc

    rc = run("build", ["cmake", "--build", str(build), "--target", *targets, "--parallel", str(args.jobs)])
    result["archive_old_verified_postbuild"] = old_exact()
    result["fixtures_unchanged_postbuild"] = fixtures_exact()
    result["source_exact_postbuild"] = source_exact()
    if rc or not all(result[k] for k in ("archive_old_verified_postbuild", "fixtures_unchanged_postbuild", "source_exact_postbuild")):
        result["outcome"] = "build-failed-or-incomplete"
        write()
        return rc or 2
    artifacts = {n: sha(build / n) for n in targets}
    for n in ("fate_world_kernel", "stage_native_project.py", "_deps/bgfx_cmake-build/cmake/bgfx/shaderc"):
        if (build / n).is_file():
            artifacts[n] = sha(build / n)
    result["artifact_sha256"] = artifacts
    if "fate_native_player" in targets:
        symbols = subprocess.check_output(["nm", "-C", str(build / "fate_native_player")], text=True)
        forbidden = r"NativeEditSession|NativeEditorWorkspace|ImGui::|CaptureNative|InspectNativeCookedAsset|DrawCookedAssetInspector|NativeMotionAudition|NativeTransitionPreview|NativeAssetReadiness|NativeEyeGazePreview"
        result["player_symbol_boundary"] = "failed" if re.search(forbidden, symbols) else "passed"
        if result["player_symbol_boundary"] != "passed":
            result["outcome"] = "shipping-symbol-boundary-failed"
            write()
            return 2
    listed = subprocess.check_output(["ctest", "--test-dir", str(build), "--show-only=json-v1"], env=env)
    (out / "ctest-list-postbuild.json").write_bytes(listed)
    registered = {t["name"]: t for t in json.loads(listed)["tests"]}
    before = {t["name"] for t in json.loads((confdir / "ctest-list.json").read_text())["tests"]}
    assert set(registered) == before and set(tests) <= before
    result["registered_count"] = len(registered)
    selected = out / "selected-tests.txt"
    selected.write_text("\n".join(tests) + "\n")
    result["outcome"] = "ctest-running"
    rc = run("ctest", ["ctest", "--test-dir", str(build), "--tests-from-file", str(selected),
                       "--output-on-failure", "--output-junit", str(out / "ctest-junit.xml"), "--parallel", "1"])
    last = build / "Testing/Temporary/LastTest.log"
    if last.is_file():
        shutil.copy2(last, out / "ctest-verbose.log")
        result["ctest_verbose_sha256"] = sha(out / "ctest-verbose.log")
    statuses = {}
    exact = False
    if (out / "ctest-junit.xml").is_file():
        cases = ET.parse(out / "ctest-junit.xml").getroot().findall(".//testcase")
        exact = collections.Counter(x.attrib["name"] for x in cases) == collections.Counter(tests)
        for case in cases:
            statuses[case.attrib["name"]] = ("failed" if case.find("failure") is not None or case.find("error") is not None or case.get("status") == "fail" else
                                             "not-run" if case.find("skipped") is not None or case.get("status") in ("notrun", "disabled") else "passed")
        result["ctest_junit_sha256"] = sha(out / "ctest-junit.xml")
    labels = collections.Counter()
    for n in tests:
        for prop in registered[n].get("properties", []):
            if prop["name"] == "LABELS":
                labels.update(prop["value"])
    result.update(ctest_status=statuses, ctest_counts=dict(collections.Counter(statuses.values())),
                  actual_membership_exact=exact, missing_actual_tests=sorted(set(tests) - set(statuses)),
                  selected_ctest_label_counts=dict(labels), fixtures_unchanged_final=fixtures_exact(),
                  archive_old_verified_final=old_exact(), new_artifacts_verified_final=artifacts_exact(artifacts),
                  source_exact_final=source_exact())
    passed = not rc and exact and result["ctest_counts"] == {"passed": len(tests)} and all(result[k] for k in ("fixtures_unchanged_final", "archive_old_verified_final", "new_artifacts_verified_final", "source_exact_final"))
    result["outcome"] = "selected-ctest-actual-pass-optional-directs-deferred" if passed else "selected-ctest-failed-or-incomplete"
    write()
    return 0 if passed else rc or 2


if __name__ == "__main__":
    raise SystemExit(main())
