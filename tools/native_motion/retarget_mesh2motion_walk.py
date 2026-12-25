#!/usr/bin/env python3
"""Offline rotation-only transfer of the pinned CC0 Mesh2Motion humanoid actions to a checked VRM 0.x rig."""
import argparse
import ctypes
import hashlib
import json
import math
import re
from pathlib import Path
import struct

WALK_SHA = "c961d6dd99856f597ef6f4d986260b5636fb55e8132ff6d0a3765cd8a34aeef1"
SPRINT_SHA = "58b43e607111b018b105df5b4f523108564208c7a4ca3401cc87a2b464464ce5"
IDLE_SUBTLE_SHA = "847e7940489504963800a04c5c25fdf29532b5f92064154c8a8cc87c74bdea30"
JUMP_AIR_SHA = "666e9f7afec6e853bda3745296ea9e92626d2fb5ffefb6d5134a66a3a178f6eb"
RUN_ANIME_SHA = "9a4009a6133fdb30839e256c15ca83123e2124f33374753c811ebd87589b9a45"
RUN_FEMALE_SHA = "24f4fbe93f6be857e77a517b3d2c1bc5f5c21b2c7dc11099658e2b4590c8752f"
JOG_SHA = "8262507f43549549daedc4c660ee68d0aec56748140d4e81fd82b2315d37c70b"
SOURCE_CLIPS = {"walk": WALK_SHA, "sprint": SPRINT_SHA,
                "idle-subtle": IDLE_SUBTLE_SHA, "jump-air": JUMP_AIR_SHA,
                "run-anime": RUN_ANIME_SHA, "run-female": RUN_FEMALE_SHA, "jog": JOG_SHA}

SHINO_SHA = "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"
FUMIRIYA_SHA = "d8fb05f33e377df028cb6b9d58c441ce68326c41fa23f6c735d40c65ae3dc710"
TARGETS = {"shino": SHINO_SHA, "fumiriya": FUMIRIYA_SHA}
MIDDLE = {"pelvis": "hips", "spine_01": "spine", "spine_02": "chest",
          "spine_03": "upperChest", "neck_01": "neck", "head": "head"}
SIDES = {"clavicle": "Shoulder", "upperarm": "UpperArm", "lowerarm": "LowerArm",
         "hand": "Hand", "thigh": "UpperLeg", "calf": "LowerLeg",
         "foot": "Foot", "ball": "Toes"}
SEMANTICS = dict(MIDDLE)
SEMANTICS.update({f"{s}_{side[0]}": f"{side}{d}"
                  for side in ("left", "right") for s,d in SIDES.items()})
IDENTITY = (0.0, 0.0, 0.0, 1.0)


def read_pinned(path, expected):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != expected or data[:4] != b"glTF":
        raise ValueError(f"Asset fingerprint mismatch: {path.name}")
    if len(data) < 20:
        raise ValueError("Truncated GLB header")
    _, version, total, length, kind = struct.unpack_from("<4sIII4s", data)
    end = 20 + length
    if version != 2 or total != len(data) or kind != b"JSON" or length % 4 or end > total:
        raise ValueError("Invalid GLB JSON chunk")
    binary = b""
    if end < total:
        if total - end < 8:
            raise ValueError("Truncated GLB binary header")
        size, kind = struct.unpack_from("<I4s", data, end)
        if kind != b"BIN\0" or size % 4 or end + 8 + size != total:
            raise ValueError("Invalid GLB binary chunk")
        binary = data[end + 8:]
    return json.loads(data[20:end]), binary


def mul(a, b):
    x,y,z,w = a
    i,j,k,l = b
    return (w*i+x*l+y*k-z*j, w*j-x*k+y*l+z*i,
            w*k+x*j-y*i+z*l, w*l-x*i-y*j-z*k)


def inv(q):
    return (-q[0], -q[1], -q[2], q[3])


def unit(q):
    length = math.sqrt(sum(x*x for x in q))
    if not math.isfinite(length) or length < 1e-8:
        raise ValueError("Invalid quaternion")
    return tuple(x/length for x in q)


def rotate(q, p):
    return mul(mul(q, (*p, 0)), inv(q))[:3]


def rig(document):
    nodes = document["nodes"]
    parents = {child: i for i, node in enumerate(nodes) for child in node.get("children", [])}
    named = {node.get("name"): i for i, node in enumerate(nodes) if node.get("name")}
    rest = {}
    def world(i):
        if i not in rest:
            node = nodes[i]
            if "matrix" in node:
                raise ValueError("This pinned converter expects TRS nodes")
            local = unit(node.get("rotation", IDENTITY))
            local_t = node.get("translation", [0, 0, 0])
            parent = parents.get(i)
            if parent is None:
                rest[i] = (local, local_t)
            else:
                q, t = world(parent)
                rest[i] = (unit(mul(q, local)), [a+b for a,b in zip(t, rotate(q,local_t))])
        return rest[i]
    return nodes, named, world


def decoder(path, document, binary):
    lib = ctypes.CDLL(str(path.resolve()))
    lib.meshopt_decodeVertexBuffer.argtypes = [
        ctypes.c_void_p, ctypes.c_size_t, ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t]
    lib.meshopt_decodeVertexBuffer.restype = ctypes.c_int
    for name in ("meshopt_decodeFilterExp", "meshopt_decodeFilterQuat"):
        fn = getattr(lib, name)
        fn.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_size_t]
        fn.restype = None
    buffers = {}
    for i, view in enumerate(document["bufferViews"]):
        ext = view["extensions"]["EXT_meshopt_compression"]
        if ext["mode"] != "ATTRIBUTES" or ext["buffer"] != 0:
            raise ValueError("Unexpected Mesh2Motion compression stream")
        stride, count = ext["byteStride"], ext["count"]
        start, length = ext["byteOffset"], ext["byteLength"]
        encoded = binary[start:start+length]
        if len(encoded) != length or stride*count != view["byteLength"] or stride*count > 1024*1024:
            raise ValueError("Unexpected compressed stream bounds")
        out = ctypes.create_string_buffer(stride*count)
        if lib.meshopt_decodeVertexBuffer(out,count,stride,encoded,length):
            raise ValueError("Meshopt decoder rejected an animation buffer")
        filter_name = ext.get("filter", "NONE")
        if filter_name == "EXPONENTIAL":
            lib.meshopt_decodeFilterExp(out,count,stride)
        elif filter_name == "QUATERNION":
            lib.meshopt_decodeFilterQuat(out,count,stride)
        elif filter_name != "NONE":
            raise ValueError("Unsupported filter")
        buffers[i] = (out.raw, stride)

    def read(index, rotation):
        a = document["accessors"][index]
        source, stride = buffers[a["bufferView"]]
        fmt = "<4h" if rotation else "<f"
        if (a["type"],a["componentType"]) != (("VEC4",5122) if rotation else ("SCALAR",5126)):
            raise ValueError("Unexpected animation accessor")
        if a["count"] > 240 or stride != struct.calcsize(fmt):
            raise ValueError("Unexpected animation accessor stride or count")
        values = [struct.unpack_from(fmt,source,a.get("byteOffset",0)+stride*i) for i in range(a["count"])]
        return [unit(value) for value in values] if rotation else [v[0] for v in values]
    return read


def resolve_target(document):
    """Bind VRM 0.x semantics to unique runtime names, not another rig's node indices."""
    vrm = document.get("extensions", {}).get("VRM", {})
    if not vrm or vrm.get("specVersion", "0.0") != "0.0":
        raise ValueError("Expected VRM 0.0 humanoid metadata")
    nodes = document["nodes"]
    names = {}
    for node in nodes:
        name = node.get("name")
        names[name] = names.get(name, 0) + 1
    roles = set(SEMANTICS.values())
    bound = {}
    used = set()
    for entry in vrm.get("humanoid", {}).get("humanBones", []):
        role = entry.get("bone")
        if role not in roles:
            continue
        index = entry.get("node")
        if role in bound or type(index) is not int or not 0 <= index < len(nodes) or index in used:
            raise ValueError(f"Duplicate or invalid VRM node for {role}")
        name = nodes[index].get("name")
        if not name or names[name] != 1:
            raise ValueError(f"VRM node name must resolve uniquely for {role}")
        bound[role] = index
        used.add(index)
    if missing := roles - bound.keys():
        raise ValueError("Missing required VRM roles: " + ", ".join(sorted(missing)))
    return {source: bound[role] for source, role in SEMANTICS.items()}


def validate_custom_target(document):
    """Reject layouts outside the converter's unscaled FK assumptions."""
    mapping = resolve_target(document)
    nodes = document["nodes"]
    parent = {}
    for i, node in enumerate(nodes):
        for child in node.get("children", []):
            if type(child) is not int or not 0 <= child < len(nodes) or child in parent:
                raise ValueError("Invalid child or multiple parents in target rig")
            parent[child] = i

    paths = {}
    for name, index in mapping.items():
        path = set()
        while index is not None:
            if index in path or len(path) >= 128:
                raise ValueError("Cyclic or overly deep target rig")
            path.add(index)
            node = nodes[index]
            if "matrix" in node or node.get("scale", [1, 1, 1]) != [1, 1, 1]:
                raise ValueError("Target requires unit-scale TRS along mapped bone paths")
            for key, size in (("translation", 3), ("rotation", 4)):
                if key in node and (not isinstance(node[key], list) or len(node[key]) != size
                                    or not all(type(x) in (int, float) and math.isfinite(x) for x in node[key])):
                    raise ValueError(f"Invalid {key} in target rig")
            index = parent.get(index)
        paths[name] = path

    chains = [list(MIDDLE)]
    for side in ("l", "r"):
        chains.extend([
            ["spine_03", *(f"{name}_{side}" for name in ("clavicle", "upperarm", "lowerarm", "hand"))],
            ["pelvis", *(f"{name}_{side}" for name in ("thigh", "calf", "foot", "ball"))],
        ])
    for chain in chains:
        for ancestor, child in zip(chain, chain[1:]):
            if mapping[ancestor] not in paths[child]:
                raise ValueError(f"Misparented target bone: {child} must descend from {ancestor}")
    _, _, pose = rig(document)
    a, b = (pose(mapping[leg])[1] for leg in ("thigh_l", "thigh_r"))
    if math.hypot(b[0] - a[0], b[2] - a[2]) < 1e-5:
        raise ValueError("Target thighs cannot define a stable horizontal heading")


def linear_rotation_values(times, values, interpolation, name):
    if (len(times) != len(values) or not values or times[0] < 0
            or not all(math.isfinite(t) for t in times)
            or any(a >= b for a, b in zip(times, times[1:]))):
        raise ValueError(f"Invalid motion keys on {name}")
    if interpolation == "LINEAR":
        return values
    if interpolation == "STEP":
        # The native track interpolates rotations. A constant authored STEP
        # channel (the pinned Sprint wrists) has exactly the same result.
        # Reject changing STEP instead of silently smoothing authored holds.
        first = unit(values[0])
        for raw in values[1:]:
            q = unit(raw)
            aligned = q if sum(a*b for a, b in zip(first, q)) >= 0 else tuple(-x for x in q)
            if any(abs(a-b) > 1.e-7 for a, b in zip(first, aligned)):
                raise ValueError(f"Unsupported changing STEP rotation on {name}")
        return [values[0]] * len(values)
    raise ValueError(f"Unsupported interpolation on {name}: {interpolation}")


def transfer(source, target, binary, lib):
    src, src_by, src_pose = rig(source)
    dst, _, dst_pose = rig(target)
    mapping = resolve_target(target)
    def heading(left, right, pose):
        a,b = pose(left)[1],pose(right)[1]
        return math.atan2(b[2]-a[2],b[0]-a[0])
    yaw = heading(src_by["thigh_l"],src_by["thigh_r"],src_pose) - heading(
        mapping["thigh_l"],mapping["thigh_r"],dst_pose)
    align = (0, math.sin(yaw/2), 0, math.cos(yaw/2))
    read = decoder(lib,source,binary)
    clip, = source["animations"]
    tracks = []
    seen = set()
    duration = 0
    for c in clip["channels"]:
        s = c["target"]["node"]
        name = src[s].get("name")
        if c["target"]["path"] != "rotation" or name not in mapping:
            continue  # Jolt owns player translation, world placement and heading.
        if name in seen:
            raise ValueError(f"Duplicate source motion channel on {name}")
        seen.add(name)
        d = mapping[name]
        sam = clip["samplers"][c["sampler"]]
        times, values = read(sam["input"],False), read(sam["output"],True)
        values = linear_rotation_values(times, values, sam.get("interpolation", "LINEAR"), name)
        duration = max(duration,times[-1])
        basis = mul(inv(dst_pose(d)[0]),mul(align,src_pose(s)[0]))
        rest_src = unit(src[s].get("rotation",IDENTITY))
        rest_dst = unit(dst[d].get("rotation",IDENTITY))
        keys = []
        for time,q in zip(times,values):
            delta = mul(basis,mul(mul(inv(rest_src),q),inv(basis)))
            q_dst = unit(mul(rest_dst,delta))
            if keys and sum(a*b for a,b in zip(keys[-1][1:],q_dst)) < 0:
                q_dst = tuple(-v for v in q_dst)
            keys.append([time,*q_dst])
        tracks.append({"node": dst[d]["name"], "rotation_xyzw": keys})
    if len(tracks) != len(mapping) or duration <= 0:
        raise ValueError(f"Unexpected rig coverage ({len(tracks)} / {len(mapping)})")
    return {"version":1,"duration_seconds":duration,"tracks":tracks}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("source", "target_vrm", "meshopt_library", "output"):
        parser.add_argument(arg, type=Path)
    parser.add_argument("--source-clip", choices=SOURCE_CLIPS, default="walk")
    target_mode = parser.add_mutually_exclusive_group()
    target_mode.add_argument("--target", choices=TARGETS, default="shino")
    target_mode.add_argument("--target-sha256", help="Permit an explicit custom VRM 0.x target with this exact file digest")
    args = parser.parse_args()
    try:
        digest = args.target_sha256
        if digest is not None and not re.fullmatch(r"[0-9a-fA-F]{64}", digest):
            raise ValueError("--target-sha256 must contain 64 hexadecimal digits")
        source, binary = read_pinned(args.source, SOURCE_CLIPS[args.source_clip])
        target, _ = read_pinned(args.target_vrm,digest.lower() if digest else TARGETS[args.target])
        if digest is not None:
            validate_custom_target(target)
        result = transfer(source,target,binary,args.meshopt_library)
        encoded = json.dumps(result,separators=(",", ":"), allow_nan=False)+"\n"
        with args.output.open("x") as f:
            f.write(encoded)
    except (ValueError, KeyError, TypeError, AttributeError, OverflowError, OSError) as exc:
        parser.exit(2, f"Retarget failed: {exc}\n")
    print(f"{len(result['tracks'])} rotation tracks; {result['duration_seconds']} s")
