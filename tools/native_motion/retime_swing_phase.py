#!/usr/bin/env python3
"""Derive a signed native Move clip; retime a calibrated leg without changing its rotations."""
import argparse
import bisect
import copy
import hashlib
import json
import math
import os
import tempfile
from pathlib import Path


def number(value):
    if isinstance(value, bool) or not isinstance(value, (float, int)):
        raise ValueError("Expected finite numeric motion data")
    try:
        result = float(value)
    except OverflowError as e:
        raise ValueError("Expected finite numeric motion data") from e
    if not math.isfinite(result):
        raise ValueError("Expected finite numeric motion data")
    return result


def sha(data):
    return hashlib.sha256(data).hexdigest()


def canonical(doc):
    return (json.dumps(doc, indent=2, allow_nan=False) + "\n").encode()


def phase_map(anchors, protected):
    if not isinstance(anchors, list) or len(anchors) < 3:
        raise ValueError("At least three [source,target] phase anchors are required")
    if any(not isinstance(a, list) or len(a) != 2 for a in anchors):
        raise ValueError("Phase anchors must be pairs")
    old, new = zip(*(tuple(number(v) for v in a) for a in anchors))
    if not all(0 <= v <= 1 for v in (*old, *new)):
        raise ValueError("Phase outside [0,1]")
    if any(b <= a for a, b in zip(old, old[1:])) or any(b <= a for a,b in zip(new,new[1:])):
        raise ValueError("Both phase columns must strictly increase")
    if old[0] != new[0] or old[-1] != new[-1] or old == new:
        raise ValueError("Nontrivial retime requires identical interval end anchors")
    begin, end, fade = (number(v) for v in protected)
    if not (0 <= begin < end <= 1 and 0 <= fade <= 1):
        raise ValueError("Invalid authored foot support")
    if not (old[-1] < begin - fade or old[0] > end + fade):
        raise ValueError("Retime interval intersects the authored support or its fade")
    return old, new


def retime_clip(clip, nodes, protected, anchors):
    if len(nodes) != 3 or len(set(nodes)) != 3 or not all(isinstance(n,str) and n for n in nodes):
        raise ValueError("Three unique authored leg track names required")
    old, new = phase_map(anchors, protected)
    duration = number(clip["duration_seconds"])
    if clip.get("version") != 1 or duration <= 0:
        raise ValueError("Expected native version-1 motion clip")
    derived = copy.deepcopy(clip)
    changes = {}
    tracks = derived["tracks"]
    if not isinstance(tracks, list):
        raise ValueError("Invalid native motion tracks")
    for name in nodes:
        matching = [t for t in tracks if t.get("node") == name]
        if len(matching) != 1:
            raise ValueError(f"Missing or duplicate leg track: {name}")
        track = matching[0]
        # Only rotation-only tracks have a proven equivalent temporal path.
        if set(track) != {"node", "rotation_xyzw"}:
            raise ValueError(f"Cannot retime track with unsupported channels: {name}")
        keys = track["rotation_xyzw"]
        if not isinstance(keys, list) or len(keys) < 2:
            raise ValueError(f"Invalid rotation track: {name}")
        prev = -1.0
        edits = []
        first_changed = last_changed = None
        for i, key in enumerate(keys):
            if not isinstance(key,list) or len(key) != 5:
                raise ValueError("Invalid rotation key")
            t, *q = [number(v) for v in key]
            if not 0 <= t <= duration + 1e-7 or t <= prev or abs(sum(v*v for v in q)-1) > 1e-4:
                raise ValueError("Invalid rotation timing or unit quaternion")
            prev = t
            phase = t / duration
            if not old[0]+1e-6 < phase < old[-1]-1e-6:
                continue
            segment = bisect.bisect_right(old, phase)-1
            x0, x1 = old[segment:segment+2]
            y0, y1 = new[segment:segment+2]
            target = y0 + (phase-x0)*(y1-y0)/(x1-x0)
            if abs(target-phase) <= 1e-8:
                continue
            key[0] = target*duration
            edits.append([phase,target])
            first_changed = i if first_changed is None else first_changed
            last_changed = i
        if first_changed is None or first_changed == 0 or last_changed == len(keys)-1:
            raise ValueError(f"No safe interior key changes: {name}")
        original = next(t for t in clip["tracks"] if t.get("node")==name)["rotation_xyzw"]
        # Adjacent interpolation intervals are affected too. Keep them wholly outside stance.
        a=original[first_changed-1][0]/duration; b=original[last_changed+1][0]/duration
        begin,end,fade=protected
        if not (b < begin-fade or a > end+fade):
            raise ValueError(f"Adjacent key interval intersects foot support: {name}")
        if not all(b[0] > a[0] for a,b in zip(keys,keys[1:])):
            raise ValueError("Retimed keys are not strictly ordered")
        if [k[1:] for k in keys] != [k[1:] for k in original]:
            raise ValueError("Unexpected rotation modification")
        changes[name] = edits
    return derived, changes


def new_file(path, payload):
    # Publish a complete immutable file without racing another writer or
    # overwriting an existing user project. The temporary file is same-filesystem.
    f = tempfile.NamedTemporaryFile(dir=path.parent, prefix=".retime-", delete=False)
    temp = Path(f.name)
    try:
        with f:
            f.write(payload)
            f.flush()
            os.fsync(f.fileno())
        try:
            os.link(temp, path)
        except FileExistsError:
            if path.is_symlink() or path.read_bytes() != payload:
                raise ValueError(f"Refusing to overwrite {path.name}")
    finally:
        temp.unlink()


def derive_project(project, output, side, anchors):
    project = project.resolve()
    if output.is_symlink() or output.parent.resolve() != project.parent or output.resolve() == project:
        raise ValueError("Output must be a distinct descriptor in the original project directory")
    original = project.read_bytes()
    desc = json.loads(original)
    locomotion = desc["character"]["locomotion"]
    support = locomotion["walk_support"][side]
    binding = locomotion["move"]
    motion = (project.parent / binding["path"]).resolve()
    if not motion.is_relative_to(project.parent) or motion == project or motion == output.resolve():
        raise ValueError("Move motion must be project-local and separate from descriptors")
    original_motion = motion.read_bytes()
    if sha(original_motion) != binding["sha256"]:
        raise ValueError("Signed Move clip fingerprint mismatch")
    derived, changes = retime_clip(json.loads(original_motion), support["nodes"],support["phase"],anchors)
    payload = canonical(derived)
    digest = sha(payload)
    derived_name = f"retimed-{digest}.move.motion.json"
    changed_desc = copy.deepcopy(desc)
    changed_desc["character"]["locomotion"]["move"] = {"path":derived_name,"sha256":digest}
    doc = canonical(changed_desc)
    # Validate destination before any write and recheck sources after deriving.
    if output.exists() and output.read_bytes()!=doc:
        raise ValueError(f"Refusing to overwrite {output.name}")
    if project.read_bytes()!=original or motion.read_bytes()!=original_motion:
        raise ValueError("Source changed while retiming")
    new_file(project.parent / derived_name, payload)
    if project.read_bytes()!=original or motion.read_bytes()!=original_motion:
        raise ValueError("Source changed before descriptor publication")
    new_file(output, doc)
    return {"source_sha256": sha(original_motion), "derived_sha256":digest,
            "side":side, "changed_phase_keys":changes,
            "protected_support":support["phase"], "derived_project":str(output)}


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("project",type=Path);p.add_argument("output_project",type=Path)
    p.add_argument("--side",choices=("left","right"),required=True)
    p.add_argument("--anchors",required=True,help="JSON [source,target] pairs, equal end anchors")
    args=p.parse_args()
    try:
        print(json.dumps(derive_project(args.project,args.output_project,args.side,json.loads(args.anchors)),indent=2))
    except (ValueError,KeyError,TypeError,OSError) as e:
        p.error(str(e))


if __name__=="__main__":
    main()
