#!/usr/bin/env python3
"""Verify fixed exact output references; atomically publish restores into a new directory."""
import argparse
import ctypes
import json
import os
from pathlib import Path
import shutil
import stat
import tempfile

from verify_segmented_archive import (
    exact_file, load_json, require, safe_name, sha, stream_segment, valid_record,
)


def regular(path):
    p = Path(path).absolute()
    require(p.resolve() == p and p.is_file() and not p.is_symlink(), "input must be regular nonsymlink")
    return p


def publish_noreplace(stage, destination):
    """Linux renameat2 RENAME_NOREPLACE; unsupported platforms fail closed."""
    require(stage.parent == destination.parent, "staging and destination parent mismatch")
    libc = ctypes.CDLL(None, use_errno=True)
    rename = getattr(libc, "renameat2", None)
    require(rename is not None, "atomic no-replace directory publication unavailable")
    rename.argtypes = [ctypes.c_int, ctypes.c_char_p, ctypes.c_int, ctypes.c_char_p, ctypes.c_uint]
    rename.restype = ctypes.c_int
    fd = os.open(stage.parent, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        if rename(fd, os.fsencode(stage.name), fd, os.fsencode(destination.name), 1) != 0:
            e = ctypes.get_errno()
            raise OSError(e, os.strerror(e), str(destination))
    finally:
        os.close(fd)


def verify_reference_archive(representation, representation_sha256, receipt, sources, destination=None, names=()):
    representation, receipt = regular(representation), regular(receipt)
    require(sha(representation) == representation_sha256, "fixed representation digest mismatch")
    rep, expected = load_json(representation), load_json(receipt)
    require(type(rep.get("version")) is int and rep["version"] == 1 and rep.get("source_receipt_sha256") == sha(receipt),
            "source receipt binding mismatch")
    require(rep.get("commit") == expected.get("commit") and rep.get("tree") == expected.get("tree"),
            "source identity mismatch")
    members, archives = rep["members"], rep["archives"]
    require(set(members) == set(expected["artifact_sha256"]) and set(archives) == set(sources),
            "representation or source membership mismatch")
    require(set(e["archive"] for e in members.values()) == set(archives), "unknown or unused archive")
    for n, e in members.items():
        safe_name(n); valid_record(e)
        require(e["sha256"] == expected["artifact_sha256"][n], "original receipt digest mismatch")
    requested = set(names)
    require(len(requested) == len(names) and requested <= set(members), "invalid requested members")
    require(bool(requested) == (destination is not None), "restore requires explicit fresh destination and members")
    if destination is not None:
        destination = Path(destination).absolute()
        require(destination.resolve() == destination and not destination.exists() and
                not destination.is_symlink() and destination.parent.is_dir(), "restore destination must be fresh")
        protected = {representation.parent, receipt.parent}
        for a, m in sources.values():
            protected.update((regular(a).parent, regular(m).parent))
        require(not any(destination.is_relative_to(p) for p in protected), "restore into source archive or receipt directory forbidden")
    # Validate all metadata and archive identities before creating staging.
    verified = {}
    for key, desc in archives.items():
        archive, manifest = map(regular, sources[key])
        require(archive.name == safe_name(desc["file"]) and archive.stat().st_size == desc["size_bytes"] and
                sha(archive) == desc["sha256"] and sha(manifest) == desc["manifest_sha256"],
                "archive or manifest digest mismatch")
        full = load_json(manifest)["members"]
        for n, e in full.items():
            safe_name(n); valid_record(e)
        selected = {n: e for n, e in members.items() if e["archive"] == key}
        for n, e in selected.items():
            require(n in full and all(full[n][k] == e[k] for k in ("sha256", "size_bytes", "mode")),
                    "reference does not match same-name materialized member")
        require("ARCHIVE-MANIFEST.json" not in full, "manifest collision")
        mst = manifest.stat()
        metadata = {"ARCHIVE-MANIFEST.json": {"sha256": sha(manifest), "size_bytes": mst.st_size,
                                               "mode": stat.S_IMODE(mst.st_mode)}}
        verified[key] = (archive, full, metadata, selected)
    stage = None
    try:
        if destination:
            stage = Path(tempfile.mkdtemp(prefix=f".{destination.name}.fate-stage-", dir=destination.parent))
            st = stage.lstat()
            stage_identity = (st.st_dev, st.st_ino)
        for archive, full, metadata, selected in verified.values():
            paths = {n: stage / n for n in requested & set(selected)} if stage else None
            stream_segment(archive, full, metadata, paths)
        if stage:
            for n in requested:
                exact_file(stage / n, members[n])
            publish_noreplace(stage, destination)
            stage = None
    finally:
        if stage is not None:
            st = stage.lstat()
            require(stat.S_ISDIR(st.st_mode) and (st.st_dev, st.st_ino) == stage_identity,
                    "staging path identity changed; refusing cleanup")
            shutil.rmtree(stage)
    return {"verified_members": len(members), "verified_archives": len(archives),
            "restored_members": len(requested)}


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("representation", type=Path)
    ap.add_argument("receipt", type=Path)
    ap.add_argument("--representation-sha256", required=True)
    ap.add_argument("--source", nargs=3, action="append", metavar=("KEY", "ARCHIVE", "MANIFEST"), required=True)
    ap.add_argument("--restore", type=Path)
    ap.add_argument("--member", action="append", default=[])
    args = ap.parse_args()
    sources = {k: (a, m) for k, a, m in args.source}
    require(len(sources) == len(args.source), "duplicate archive keys")
    print(json.dumps(verify_reference_archive(args.representation, args.representation_sha256, args.receipt, sources, args.restore, args.member)))


if __name__ == "__main__":
    main()
