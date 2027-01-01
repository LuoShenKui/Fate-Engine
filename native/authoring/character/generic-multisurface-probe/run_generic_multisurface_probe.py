"""Independent cold actual importer subprocesses against pinned abstract bytes."""
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

from make_generic_multisurface_probe import make

EXPECTED = {
    "separate": (4528, "bea266b99ef4ff11b1a94d058241ea5b880ff1c60b5558cd272d3985c6e766df"),
    "shared": (4204, "bad97c5751221ab7318346acf6d27220dc8a10f21224328c440cd06e042676b0"),
}

SUCCESS = (
    b"abstract three-surface import separate palettes; indexed neutral/pose ownership exact within 2e-6; no human/art/admission\n"
    b"abstract three-surface import shared palettes; indexed neutral/pose ownership exact within 2e-6; no human/art/admission\n"
)

def need(ok, message):
    if not ok:
        raise RuntimeError(message)

def witness(raw):
    return len(raw), hashlib.sha256(raw).hexdigest()

def inventory(directory):
    for layout, expected in EXPECTED.items():
        need(witness((directory / (layout + ".glb")).read_bytes()) == expected,
             "Generated abstract fixture digest differs: " + layout)

def main():
    need(len(sys.argv) == 3, "NATIVE_PROBE BUILD_DIR required")
    exe, base = Path(sys.argv[1]), Path(sys.argv[2])
    need(exe.is_file() and base.is_dir(), "Actual native executable and build folder required")
    # Keep both successful and failed evidence under a unique, owned directory.
    # No existing fixture or source is overwritten; only fresh abstract bytes.
    out = Path(tempfile.mkdtemp(prefix="generic-multisurface-", dir=base))
    print("Abstract fixture and actual receipts:", out, flush=True)
    for layout, expected in EXPECTED.items():
        raw = make(layout == "shared")
        need(witness(raw) == expected, "Abstract generator differs: " + layout)
        with (out / (layout + ".glb")).open("xb") as f:
            f.write(raw)
    inventory(out)
    first = None
    for stage in ("first", "cold"):
        try:
            result = subprocess.run([str(exe.resolve()), str(out / "separate.glb"), str(out / "shared.glb")],
                                    capture_output=True, timeout=10, check=False)
            observed = result.stdout, result.stderr
            failure = None if result.returncode == 0 else "nonzero exit " + str(result.returncode)
        except subprocess.TimeoutExpired as exc:
            # run() kills and waits before raising; preserve partial actual bytes.
            observed = exc.stdout or b"", exc.stderr or b""
            failure = "timeout"
        for suffix, content in zip(("stdout", "stderr"), observed):
            with (out / (stage + "." + suffix + ".log")).open("xb") as f:
                f.write(content)
        with (out / (stage + ".status.log")).open("x", encoding="utf-8") as f:
            f.write((failure or "exit 0") + "\n")
        inventory(out)
        need(failure is None, "Actual native " + stage + " failed: " + str(failure) + "; logs preserved")
        need(observed == (SUCCESS, b""), "Actual native exact positive witnesses absent; logs preserved")
        if first is None:
            first = observed
        else:
            need(first == observed, "Independent cold native output differs")
    with (out / "cold-replay.txt").open("x", encoding="utf-8") as f:
        f.write("Exact stdout/stderr and both input SHA-256 on independent actual cold process: PASS\n")
    print(first[0].decode("utf-8"), end="")
    print("Independent actual cold process exact; both abstract GLB hashes preserved.")

if __name__ == "__main__":
    main()
