#!/usr/bin/env python3
"""Actual same installed Editor parent SDL/Vulkan operator; no OS window claim."""
import importlib.util
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import time

from native_project_v2_physical_fixture import PIN, inventory, read, sha


def stamps(root):
    return {p.relative_to(root): p.stat().st_mtime_ns for p in root.rglob("*") if p.is_file()}


def process_row(pid):
    try:
        raw = (Path("/proc") / str(pid) / "stat").read_text()
        fields = raw[raw.rfind(")") + 2:].split()
        return int(fields[1]), fields[19]
    except (FileNotFoundError, ProcessLookupError, PermissionError):
        return None


def observed_children(parent, executable, candidate, fingerprint):
    """Independent opportunistic procfs observation, not process authority."""
    result = set()
    try:
        paths = list(Path("/proc").iterdir())
    except PermissionError:
        return result
    for path in paths:
        if not path.name.isdecimal():
            continue
        pid = int(path.name)
        row = process_row(pid)
        if not row or row[0] != parent:
            continue
        try:
            args = (path / "cmdline").read_bytes().split(b"\0")
            if len(args) < 2 or args[1] != b"--smoke-local-draft-preview-headless":
                continue
            if process_row(pid) != row:
                continue
            same = os.path.samefile(path / "exe", executable)
            if process_row(pid) == row:
                assert args == [os.fsencode(f"/proc/{parent}/exe"), b"--smoke-local-draft-preview-headless",
                                os.fsencode(candidate), fingerprint.encode(), b""], args
                assert same
                result.add((pid, row[1]))
        except (FileNotFoundError, ProcessLookupError, PermissionError):
            continue
    return result


def main(repo, executable, source, disabled=False):
    assert executable.name == "fate_native_room" and executable.is_file() and sha(source) == PIN
    original_inventory, original_times = inventory(source.parent), stamps(source.parent)
    spec = importlib.util.spec_from_file_location("native_stage", repo / "native/stage_native_project.py")
    stage = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(stage)
    closure = stage.Closure(source.parent, owner_internal_original=True)
    entry = closure.collect(source)
    deps = {k.as_posix(): v for k, v in closure.inputs.items() if k != entry}
    # Intentionally retained on every outcome, including accepted tests.
    # An abnormal parent exit may leave a real companion or its WorldKernel
    # alive; optional procfs enumeration cannot certify absence. Never
    # auto-delete this source/draft or kill an unknown descendant.
    parent = Path(tempfile.mkdtemp(prefix="fate-native-bounded-draft-")).resolve()
    print(f"Owned disposable fixture retained for explicit verified cleanup: {parent}", flush=True)
    root = parent / "saved-v1"
    for rel, digest in closure.inputs.items():
        out = root / rel
        out.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(source.parent / rel, out)
        assert sha(out) == digest
    opened = root / entry
    recipe = root / read(opened)["recipe"]
    (root / "unconsumed-sentinel.txt").write_text("not a dependency")
    before, before_times = inventory(root), stamps(root)
    candidate = parent / "saved-v1.bounded-draft" / "bounded.draft.project.json"
    mode = "--smoke-test-local-draft-parent-operator"
    if disabled:
        result = subprocess.run([str(executable), mode, str(opened), str(recipe)], capture_output=True, text=True)
        assert result.returncode != 0 and "disabled-by-default disposable test fixture only" in result.stderr
        assert not candidate.exists() and inventory(root) == before and stamps(root) == before_times
        assert inventory(source.parent) == original_inventory and stamps(source.parent) == original_times
        print("Same-editor operator test mode refused exact valid disposable source with test capability OFF.")
        return
    observed = set()
    observer_error = None
    observed_candidate_sha = None
    # No Python forced kill or detached helper. Actual editor controller
    # retains its child through orderly reap; outer CTest is the watchdog.
    with (parent / "stdout.log").open("w+b") as stdout, (parent / "stderr.log").open("w+b") as stderr:
        proc = subprocess.Popen([str(executable), mode, str(opened), str(recipe)], stdout=stdout, stderr=stderr)
        while proc.poll() is None:
            if observer_error is None and candidate.is_file():
                try:
                    if observed_candidate_sha is None:
                        observed_candidate_sha = sha(candidate)
                    observed |= observed_children(proc.pid, executable, candidate, observed_candidate_sha)
                except Exception as exc:
                    # Do not unwind the disposable fixture or stop the
                    # parent while its actual child is still alive.
                    observer_error = exc
            time.sleep(.02)
        stdout.seek(0); stderr.seek(0)
        text = stdout.read().decode("utf-8", errors="replace")
        errors = stderr.read().decode("utf-8", errors="replace")
    print(text + errors, end="")
    assert proc.returncode == 0, proc.returncode
    assert observer_error is None, observer_error
    assert candidate.is_file()
    fingerprint = sha(candidate)
    assert observed_candidate_sha in (None, fingerprint)
    assert text.count(f"DRAFT_PARENT_UI_BUSY {fingerprint} ") == 1
    assert text.count(f"DRAFT_PARENT_UI_COMPLETED {fingerprint}") == 1
    assert text.count(f"DRAFT_PARENT_UI_STALE_REFUSED {fingerprint}") == 1
    records = [line.split() for line in text.splitlines() if line.startswith("DRAFT_UI_CANDIDATE ")]
    assert records == [["DRAFT_UI_CANDIDATE", "1", fingerprint, PIN, str(len(deps))]], records
    doc = read(candidate)
    assert doc["version"] == 2 and doc["profile"] == "humanoid-routed-physical-cpu-bounded"
    assert doc["additional_actors"] == [] and doc["dependency_sha256"] == deps
    assert inventory(candidate.parent) == {**deps, candidate.name: fingerprint}
    assert inventory(root) == before and stamps(root) == before_times
    assert inventory(source.parent) == original_inventory and stamps(source.parent) == original_times
    assert not (parent / "candidate-four").exists()
    assert not (parent / "saved-v1.bounded-draft.fate-bounded-draft-pending").exists()
    for pid, start in observed:
        row = process_row(pid)
        assert not row or row[1] != start, "Observed exact companion survived parent"
    # Some cloud procfs implementations hide child enumeration. Do not
    # claim independent PID observation if absent; strict actual parent
    # child-exit/EOF/receipt/revalidation UI gate above still required.
    assert len(observed) <= 1, observed
    print(f"Independent same-editor companion PID identities observed={len(observed)}; no observed survivor.")
    print("Actual same-binary offscreen parent operator accepted one saved candidate, stale refusal; no live window or review.")


if __name__ == "__main__":
    assert len(sys.argv) == 4 or (len(sys.argv) == 5 and sys.argv[4] == "--disabled")
    main(*(Path(x).resolve() for x in sys.argv[1:4]), disabled=len(sys.argv)==5)
