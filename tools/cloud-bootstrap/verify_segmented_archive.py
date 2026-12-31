#!/usr/bin/env python3
"""Verify immutable direct/segmented archives; restore only to a fresh explicit directory."""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import re
import stat
import tarfile

HEX = re.compile(r"[0-9a-f]{64}\Z")
MANIFEST = "SOURCE-AND-ARCHIVE-SHA256SUMS"


def require(condition, message):
    if not condition:
        raise ValueError(message)


def safe_name(name):
    require(isinstance(name, str) and name and "\\" not in name and "\0" not in name, "unsafe path")
    p = PurePosixPath(name)
    require(not p.is_absolute() and str(p) == name and all(x not in ("", ".", "..") for x in p.parts), "unsafe path")
    return name


def inside(root, name, *, absent_ok=False):
    name = safe_name(name)
    p = root / name
    require(p.resolve() == p and p.is_relative_to(root), "symlink or escaping path")
    if absent_ok and not p.exists():
        return p
    require(p.is_file() and not p.is_symlink(), "missing/nonregular member: " + name)
    return p


def sha(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def original_manifest(root):
    p = inside(root, MANIFEST)
    result = {}
    for line in p.read_text().splitlines():
        h, sep, n = line.partition("  ")
        require(sep and HEX.fullmatch(h) and safe_name(n) not in result, "invalid/duplicate original manifest")
        result[n] = h
    require(result, "empty original manifest")
    return p, result


def exact_file(path, expected):
    s = path.stat()
    require(stat.S_ISREG(s.st_mode) and s.st_size == expected["size_bytes"] and
            stat.S_IMODE(s.st_mode) == expected["mode"] and sha(path) == expected["sha256"],
            "file size/mode/hash mismatch: " + path.name)


def valid_record(e):
    require(isinstance(e, dict) and isinstance(e.get("sha256"), str) and HEX.fullmatch(e["sha256"]) and
            type(e.get("size_bytes")) is int and e["size_bytes"] >= 0 and
            type(e.get("mode")) is int and 0 <= e["mode"] <= 0o777, "invalid member record")


def load_json(path):
    def reject_duplicates(pairs):
        result = {}
        for key, value in pairs:
            require(key not in result, "duplicate JSON key")
            result[key] = value
        return result
    return json.loads(path.read_text(), object_pairs_hook=reject_duplicates)


def stream_segment(segment, expected, metadata, write_members=None):
    import zstandard
    seen = set()
    with segment.open("rb") as raw, zstandard.ZstdDecompressor().stream_reader(raw) as decoded, tarfile.open(fileobj=decoded, mode="r|") as archive:
        for member in archive:
            n = safe_name(member.name)
            require(member.isfile() and not member.issym() and not member.islnk() and n not in seen,
                    "nonregular or duplicate compressed member")
            e = expected.get(n) or metadata.get(n)
            require(e is not None, "unexpected compressed member: " + n)
            require(member.size == e["size_bytes"] and member.mode == e["mode"], "compressed size/mode mismatch: " + n)
            stream = archive.extractfile(member)
            require(stream is not None, "compressed member unavailable")
            digest = hashlib.sha256()
            dest = write_members.get(n) if write_members else None
            output = None
            try:
                if dest is not None:
                    dest.parent.mkdir(parents=True, exist_ok=True)
                    output = dest.open("xb")
                while chunk := stream.read(1024 * 1024):
                    digest.update(chunk)
                    if output is not None:
                        output.write(chunk)
            finally:
                if output is not None:
                    output.close()
            require(digest.hexdigest() == e["sha256"], "compressed digest mismatch: " + n)
            if dest is not None:
                dest.chmod(e["mode"])
                exact_file(dest, e)
            seen.add(n)
    require(seen == set(expected) | set(metadata), "missing compressed member")


def verify_archive(archive_dir, representation=None, required_hashes=None):
    """Return authoritative path->record mapping, optionally verify exact prior artifact subset."""
    root = Path(archive_dir).resolve(strict=True)
    manifest, original = original_manifest(root)
    if required_hashes is not None:
        require(all(original.get(safe_name(n)) == h for n, h in required_hashes.items()), "required artifact not in original manifest")
    if representation is None:
        records = {}
        for n, h in original.items():
            p = inside(root, n)
            s = p.stat()
            require(sha(p) == h, "direct archive digest mismatch: " + n)
            records[n] = {"sha256": h, "size_bytes": s.st_size, "mode": stat.S_IMODE(s.st_mode), "storage": "direct"}
        return records, {}
    rep = Path(representation).absolute()
    require(rep.resolve() == rep and rep.is_file() and not rep.is_symlink(), "invalid representation path")
    data = load_json(rep)
    require(data.get("version") == 1 and data.get("original_manifest_sha256") == sha(manifest), "original manifest binding mismatch")
    records, segments = data.get("members"), data.get("segments")
    require(isinstance(records, dict) and set(records) == set(original) and isinstance(segments, dict), "representation membership mismatch")
    by_segment = {}
    for n, e in records.items():
        safe_name(n); valid_record(e)
        require(e["sha256"] == original[n], "representation digest not original: " + n)
        storage = e.get("storage")
        require(storage == "direct" or (isinstance(storage, str) and storage in segments), "unknown storage")
        p = inside(root, n, absent_ok=storage != "direct")
        if p.exists():
            exact_file(p, e)
        if storage != "direct":
            by_segment.setdefault(storage, {})[n] = e
    require(set(segments) == set(by_segment), "unused segment")
    resolved = {}
    for key, seg in segments.items():
        require(isinstance(seg, dict) and HEX.fullmatch(seg.get("sha256", "")) and type(seg.get("size_bytes")) is int, "invalid segment descriptor")
        file = inside(rep.parent, seg["file"])
        require(file.stat().st_size == seg["size_bytes"] and sha(file) == seg["sha256"], "segment size/hash mismatch")
        metadata = seg.get("metadata_members", {})
        require(isinstance(metadata, dict) and not set(metadata) & set(records), "metadata collides with original member")
        for n, e in metadata.items():
            safe_name(n); valid_record(e)
        stream_segment(file, by_segment[key], metadata)
        resolved[key] = (file, by_segment[key], metadata)
    return records, resolved


def restore(archive_dir, representation, destination, names):
    root = Path(archive_dir).resolve(strict=True)
    dest = Path(destination).absolute()
    require(dest.resolve() == dest and not dest.exists() and not dest.is_symlink() and dest.parent.is_dir(), "restore destination must be fresh and nonsymlink")
    require(not dest.is_relative_to(root), "restore into original archive forbidden")
    records, segments = verify_archive(root, representation)
    require(names and len(set(names)) == len(names) and all(safe_name(n) in records for n in names), "invalid requested member list")
    dest.mkdir(exist_ok=False)
    wanted = {}
    for n in names:
        e = records[n]
        target = dest / n
        if e["storage"] == "direct":
            target.parent.mkdir(parents=True, exist_ok=True)
            with inside(root, n).open("rb") as src, target.open("xb") as dst:
                while chunk := src.read(1024 * 1024):
                    dst.write(chunk)
            target.chmod(e["mode"]); exact_file(target, e)
        else:
            wanted.setdefault(e["storage"], {})[n] = target
    for key, paths in wanted.items():
        segment, expected, metadata = segments[key]
        stream_segment(segment, expected, metadata, paths)
    require(all((dest / n).is_file() for n in names), "restore incomplete")
    return dest


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    sub = ap.add_subparsers(dest="action", required=True)
    for action in ("verify", "restore"):
        op = sub.add_parser(action)
        op.add_argument("archive", type=Path)
        op.add_argument("--representation", type=Path)
        if action == "restore":
            op.add_argument("destination", type=Path)
            op.add_argument("member", nargs="+")
    args = ap.parse_args()
    if args.action == "verify":
        records, segments = verify_archive(args.archive, args.representation)
        print(json.dumps({"verified_members": len(records), "verified_segments": len(segments)}))
    else:
        restore(args.archive, args.representation, args.destination, args.member)
        print(json.dumps({"restored": len(args.member), "new_destination": True}))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
