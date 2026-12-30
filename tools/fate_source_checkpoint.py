#!/usr/bin/env python3
"""Create and verify a recoverable Git source/asset checkpoint (no network)."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import tempfile
from typing import Optional
import zipfile

SCHEMA = "fate.source-checkpoint.v1"
PATCH = "candidate.patch"
RECEIPT = "receipt.json"
HEX_ID = re.compile(r"(?:[0-9a-f]{40}|[0-9a-f]{64})\Z")


class CheckpointError(RuntimeError):
    pass


def sha256(data: bytes) -> str:
    return hashlib.sha256(data).hexdigest()


def git(repo: Path, *args: str, data: Optional[bytes] = None,
        index: Optional[Path] = None) -> bytes:
    # Isolate temporary verification from the user's actual index and overrides.
    env = os.environ.copy()
    for key in ("GIT_INDEX_FILE", "GIT_DIR", "GIT_WORK_TREE", "GIT_COMMON_DIR",
                "GIT_OBJECT_DIRECTORY", "GIT_ALTERNATE_OBJECT_DIRECTORIES"):
        env.pop(key, None)
    if index is not None:
        env["GIT_INDEX_FILE"] = str(index)
    result = subprocess.run(
        ["git", "-C", str(repo), "-c", "core.quotepath=true", *args],
        input=data, stdout=subprocess.PIPE, stderr=subprocess.PIPE, env=env,
        check=False,
    )
    if result.returncode != 0:
        raise CheckpointError(
            f"git {' '.join(args)} failed ({result.returncode}): "
            f"{result.stderr.decode(errors='replace').strip()}"
        )
    return result.stdout


def oid(repo: Path, revision: str, suffix: str) -> str:
    value = git(repo, "rev-parse", "--verify", "--end-of-options",
                f"{revision}^{{{suffix}}}").decode().strip()
    if not HEX_ID.fullmatch(value):
        raise CheckpointError(f"Invalid Git object id: {value}")
    return value


def require_clean(repo: Path):
    if git(repo, "status", "--porcelain=v1", "-z", "--untracked-files=all",
           "--ignore-submodules=none"):
        raise CheckpointError("Repository is dirty; commit all intended tracked and "
                              "nonignored untracked deliverables first.")


def patch_tree(repo: Path, base: str, patch: bytes) -> str:
    """Apply to a temporary index and verify exact candidate tree, not the worktree."""
    with tempfile.TemporaryDirectory(prefix="fate-checkpoint-index-") as tmp:
        index = Path(tmp) / "index"
        git(repo, "read-tree", base, index=index)
        if patch:
            git(repo, "apply", "--cached", "--check", "--whitespace=nowarn",
                "-", index=index, data=patch)
            git(repo, "apply", "--cached", "--whitespace=nowarn",
                "-", index=index, data=patch)
        return git(repo, "write-tree", index=index).decode().strip()


def read_checkpoint(archive: Path) -> tuple[dict, bytes]:
    with zipfile.ZipFile(archive) as z:
        # No extraction; reject extras and duplicate names, including traversal entries.
        if sorted(z.namelist()) != sorted([RECEIPT, PATCH]):
            raise CheckpointError("Archive must contain exactly receipt.json and candidate.patch.")
        receipt = json.loads(z.read(RECEIPT))
        patch = z.read(PATCH)
    if not isinstance(receipt, dict) or receipt.get("schema") != SCHEMA:
        raise CheckpointError("Unsupported checkpoint receipt.")
    for name in ("base_commit", "candidate_commit", "candidate_tree"):
        value = receipt.get(name)
        if not isinstance(value, str) or not HEX_ID.fullmatch(value):
            raise CheckpointError(f"Invalid receipt {name}.")
    if (receipt.get("patch_bytes") != len(patch)
            or receipt.get("patch_sha256") != sha256(patch)):
        raise CheckpointError("Checkpoint patch SHA-256/length mismatch.")
    if receipt.get("acceptance") != {"source_recoverable": True,
                                     "compile": "not_evaluated",
                                     "function": "not_evaluated",
                                     "visual": "not_evaluated"}:
        raise CheckpointError("Receipt may attest source recoverability only.")
    return receipt, patch


def verify(repo: Path, archive: Path) -> tuple[dict, bytes]:
    receipt, patch = read_checkpoint(archive)
    # Verification needs the pinned base only; candidate commit may have been lost.
    base = oid(repo, receipt["base_commit"], "commit")
    if base != receipt["base_commit"]:
        raise CheckpointError("Pinned base commit mismatch.")
    actual = patch_tree(repo, base, patch)
    if actual != receipt["candidate_tree"]:
        raise CheckpointError(f"Candidate tree mismatch: expected {receipt['candidate_tree']}, "
                              f"reconstructed {actual}.")
    return receipt, patch


def create(repo: Path, base_ref: str, archive: Path) -> dict:
    require_clean(repo)
    base = oid(repo, base_ref, "commit")
    candidate = oid(repo, "HEAD", "commit")
    tree = oid(repo, candidate, "tree")
    git(repo, "merge-base", "--is-ancestor", base, candidate)
    patch = git(repo, "diff", "--no-ext-diff", "--no-textconv", "--binary",
                "--full-index", "--no-renames", "--no-color", "--src-prefix=a/",
                "--dst-prefix=b/", base, candidate, "--")
    if patch_tree(repo, base, patch) != tree:
        raise CheckpointError("Binary diff does not reproduce the candidate tree exactly.")
    receipt = {
        "schema": SCHEMA,
        "base_commit": base,
        "candidate_commit": candidate,
        "candidate_tree": tree,
        "patch_bytes": len(patch),
        "patch_sha256": sha256(patch),
        "acceptance": {"source_recoverable": True, "compile": "not_evaluated",
                       "function": "not_evaluated", "visual": "not_evaluated"},
    }
    # Exclusive creation avoids replacing an existing durable checkpoint.
    with zipfile.ZipFile(archive, "x", compression=zipfile.ZIP_DEFLATED) as z:
        z.writestr(RECEIPT, json.dumps(receipt, indent=2, sort_keys=True) + "\n")
        z.writestr(PATCH, patch)
    # Read the actual persisted artifact and verify against the base.
    verify(repo, archive)
    return receipt


def restore(repo: Path, archive: Path) -> dict:
    require_clean(repo)
    receipt, patch = verify(repo, archive)
    if oid(repo, "HEAD", "commit") != receipt["base_commit"]:
        raise CheckpointError("Restore requires a clean checkout at the exact pinned base commit.")
    if patch:
        # Check working tree and index as well (e.g. ignored file collisions), then apply.
        git(repo, "apply", "--index", "--check", "--whitespace=nowarn", "-", data=patch)
        git(repo, "apply", "--index", "--whitespace=nowarn", "-", data=patch)
    actual = git(repo, "write-tree").decode().strip()
    if actual != receipt["candidate_tree"]:
        raise CheckpointError("Restored index does not match candidate tree.")
    if git(repo, "diff", "--name-only", "-z"):
        raise CheckpointError("Restored worktree differs from restored index.")
    return receipt


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--repo", type=Path, default=Path.cwd(),
                        help="Existing Git repository (defaults to current directory).")
    commands = parser.add_subparsers(dest="command", required=True)
    create_parser = commands.add_parser("create", help="Archive current committed HEAD against base.")
    create_parser.add_argument("--base", required=True)
    create_parser.add_argument("archive", type=Path)
    for command in ("verify", "restore"):
        commands.add_parser(command).add_argument("archive", type=Path)
    args = parser.parse_args()
    try:
        if args.command == "create":
            result = create(args.repo, args.base, args.archive)
        elif args.command == "verify":
            result, _ = verify(args.repo, args.archive)
        else:
            result = restore(args.repo, args.archive)
        print(json.dumps(result, indent=2, sort_keys=True))
        return 0
    except (CheckpointError, OSError, ValueError, KeyError, zipfile.BadZipFile) as exc:
        parser.exit(1, f"Checkpoint rejected: {exc}\n")


if __name__ == "__main__":
    raise SystemExit(main())
