#!/usr/bin/env python3
"""Offline rotation-only transfer of the pinned CC0 Mesh2Motion Walk to the pinned Shino rig."""
import argparse
import ctypes
import hashlib
import json
import math
from pathlib import Path
import struct

WALK_SHA = "c961d6dd99856f597ef6f4d986260b5636fb55e8132ff6d0a3765cd8a34aeef1"
SHINO_SHA = "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"
MIDDLE = {"pelvis": "Hips", "spine_01": "Spine", "spine_02": "Chest",
          "spine_03": "UpperChest", "neck_01": "Neck", "head": "Head"}
SIDES = {"clavicle": "Shoulder", "upperarm": "UpperArm", "lowerarm": "LowerArm",
         "hand": "Hand", "thigh": "UpperLeg", "calf": "LowerLeg",
         "foot": "Foot", "ball": "ToeBase"}
IDENTITY = (0.0, 0.0, 0.0, 1.0)


def read_pinned(path, expected):
    data = path.read_bytes()
    if hashlib.sha256(data).hexdigest() != expected or data[:4] != b"glTF":
        raise ValueError(f"Asset fingerprint mismatch: {path.name}")
    length = struct.unpack_from("<I", data, 12)[0]
    return json.loads(data[20:20 + length]), data[28 + length:]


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


def transfer(source, target, binary, lib):
    src, src_by, src_pose = rig(source)
    dst, dst_by, dst_pose = rig(target)
    mapping = {s: f"J_Bip_C_{d}" for s,d in MIDDLE.items()}
    mapping.update({f"{s}_{side.lower()}": f"J_Bip_{side}_{d}" for side in "LR" for s,d in SIDES.items()})
    def heading(left,right,by,pose):
        a,b = pose(by[left])[1],pose(by[right])[1]
        return math.atan2(b[2]-a[2],b[0]-a[0])
    yaw = heading("thigh_l","thigh_r",src_by,src_pose) - heading(
        "J_Bip_L_UpperLeg","J_Bip_R_UpperLeg",dst_by,dst_pose)
    align = (0, math.sin(yaw/2), 0, math.cos(yaw/2))
    read = decoder(lib,source,binary)
    clip, = source["animations"]
    tracks = []
    duration = 0
    for c in clip["channels"]:
        s = c["target"]["node"]
        name = src[s].get("name")
        if c["target"]["path"] != "rotation" or name not in mapping:
            continue  # Jolt owns player translation, world placement and heading.
        d = dst_by[mapping[name]]
        sam = clip["samplers"][c["sampler"]]
        times, values = read(sam["input"],False), read(sam["output"],True)
        if len(times) != len(values) or not values or (
            sam.get("interpolation","LINEAR") != "LINEAR" and len(values) != 1):
            raise ValueError(f"Unsupported motion channel on {name}")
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
        tracks.append({"node": mapping[name], "rotation_xyzw": keys})
    if len(tracks) != len(mapping) or duration <= 0:
        raise ValueError(f"Unexpected rig coverage ({len(tracks)} / {len(mapping)})")
    return {"version":1,"duration_seconds":duration,"tracks":tracks}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("walk", "shino", "meshopt_library", "output"):
        parser.add_argument(arg, type=Path)
    args = parser.parse_args()
    walk, binary = read_pinned(args.walk,WALK_SHA)
    shino, _ = read_pinned(args.shino,SHINO_SHA)
    result = transfer(walk,shino,binary,args.meshopt_library)
    with args.output.open("x") as f:
        f.write(json.dumps(result,separators=(",", ":"))+"\n")
    print(f"{len(result['tracks'])} rotation tracks; {result['duration_seconds']} s")
