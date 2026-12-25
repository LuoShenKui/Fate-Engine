#!/usr/bin/env python3
"""Produce an isolated, review-only cheek corrective for the pinned CC0 Shino rig."""
import argparse
from hashlib import sha256
import json
import math
from pathlib import Path
import shutil
import struct

FACE = "F00_000_00_Face_00_SKIN"
PIN = "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5"


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def digest(data):
    return sha256(data).hexdigest()


def write(path, data):
    content = json.dumps(data, separators=(",", ":"), ensure_ascii=False).encode()
    path.write_bytes(content)
    return digest(content)


def smooth(lo, hi, x):
    v = max(0., min(1., (x-lo)/(hi-lo)))
    return v*v*(3.-2.*v)


def band(a,b,c,d,x):
    return smooth(a,b,x)*(1.-smooth(c,d,x))


def author(source, output, side="right", right_live_pitch=False, left_live_pitch=False):
    require(side in ("right", "left", "both"), "Unknown cheek side")
    require(not right_live_pitch or side=="right", "Moving-street pitch is scoped to the right cheek")
    require(not left_live_pitch or side in ("left","both"), "Left live pitch requires a left corrective")
    sides = ("left", "right") if side=="both" else (side,)
    source, output = source.resolve(), output.resolve()
    require(source.is_dir() and output != source and source not in output.parents, "Expected a separate review directory")
    original = {str(f.relative_to(source)):digest(f.read_bytes()) for f in source.rglob("*") if f.is_file()}
    with_mesh = output / "corrective"
    shutil.copytree(source, with_mesh)
    project_path = with_mesh / "fate.project.json"
    project = json.loads(project_path.read_bytes())
    marker = project["character"]
    manifest_path = with_mesh / marker["asset_manifest"]
    manifest = json.loads(manifest_path.read_bytes())
    asset_path = manifest_path.parent / manifest["runtime"]["entry"]
    blob = asset_path.read_bytes()
    require(digest(blob) == manifest["runtime"]["sha256"] == PIN, "Expected the exact original Shino CC0 mesh")
    require(manifest["license"]["id"] == "CC0-1.0", "Unexpected source licence")
    tag, version, total, n, chunk = struct.unpack_from("<4sIII4s",blob)
    require((tag,version,total,chunk)==(b"glTF",2,len(blob),b"JSON"), "Bad GLB header")
    size, chunk = struct.unpack_from("<I4s",blob,20+n)
    require(chunk == b"BIN\0" and len(blob)==28+n+size, "Unexpected extra GLB chunks")
    doc = json.loads(blob[20:20+n])
    raw = bytearray(blob[28+n:])
    require(len(doc["buffers"]) == 1, "Expected one original VRM buffer")
    face_id, = (i for i,m in enumerate(doc["materials"]) if m.get("name") == FACE)
    mesh_index, = (i for i,m in enumerate(doc["meshes"])
                   if any(p.get("material")==face_id for p in m["primitives"]))
    mesh = doc["meshes"][mesh_index]
    primitives = mesh["primitives"]
    position, = {p["attributes"]["POSITION"] for p in primitives}
    before_targets, = {len(p["targets"]) for p in primitives}
    require(before_targets == 41, "Original Shino expression slots changed")

    def read(i, columns, fmt):
        a=doc["accessors"][i]; v=doc["bufferViews"][a["bufferView"]]
        require("sparse" not in a and v["buffer"]==0, "Expected the original packed accessor")
        require(a["componentType"]=={"f":5126,"H":5123,"I":5125,"B":5121}[fmt], "Unexpected accessor type")
        f = struct.Struct("<"+fmt*columns)
        stride=v.get("byteStride",f.size)
        start=v.get("byteOffset",0)+a.get("byteOffset",0)
        return [f.unpack_from(raw,start+j*stride) for j in range(a["count"])]

    positions=read(position,3,"f")
    face=set(); protected=set()
    for p in primitives:
        i=p["indices"]
        fmt={5125:"I",5123:"H",5121:"B"}[doc["accessors"][i]["componentType"]]
        (face if p["material"]==face_id else protected).update(row[0] for row in read(i,1,fmt))
    # Keep coincident UV copies together and exclude seams with eyes/mouth/non-face.
    key=lambda xyz:tuple(round(x,6) for x in xyz)
    excluded={key(positions[i]) for i in protected}
    # Mirroring the full right patch intersects the approved eye-layer footprint.
    # The left review therefore authors only the lower cheek/upper jaw region.
    def shape(cheek):
        sign=1 if cheek=="right" else -1
        height_band=(1.419,1.450,1.483,1.516) if cheek == "right" else (1.413,1.432,1.447,1.468)
        delta=[]
        for i,p in enumerate(positions):
            x,y,z=p
            if i in face and key(p) not in excluded:
                w=band(.040,.061,.092,.110,sign*x)*band(*height_band,y)*band(-.104,-.086,-.028,.004,z)
            else:
                w=0.
            delta.append((-sign*.0038*w,.00075*w,-.0014*w) if w else (0.,0.,0.))
        active={i for i,d in enumerate(delta) if d!=(0.,0.,0.)}
        require(len(active)>=20 and not (active & protected), "Cheek shape has empty or unsafe mesh support")
        require(len({key(positions[i]) for i in active})>=15, "Too few unique editable cheek vertices")
        displacement=max(math.sqrt(sum(x*x for x in d)) for d in delta)
        require(0.002 < displacement < .005, "Corrective displacement is outside the review budget")


        return delta, active, displacement

    raw_base=bytes(raw)
    def append(values):
        base=len(raw)
        raw.extend(b"".join(struct.pack("<3f",*d) for d in values))
        view=len(doc["bufferViews"])
        doc["bufferViews"].append(dict(buffer=0,byteOffset=base,byteLength=len(raw)-base))
        i=len(doc["accessors"])
        doc["accessors"].append(dict(bufferView=view,componentType=5126,count=len(values),type="VEC3",
            min=list(map(min,zip(*values))),max=list(map(max,zip(*values)))))
        return i
    zero_index=append([(0.,0.,0.)]*len(positions))
    names=mesh.setdefault("extras",{}).setdefault("targetNames",[f"original-{j}" for j in range(before_targets)])
    require(len(names)==before_targets, "Unexpected target names")
    authored={}
    occupied=set()
    for cheek in sides:
        target=f"NPR review - near cheek at {cheek} three-quarter"
        require(target not in names, "Unexpected target name")
        delta,active,displacement=shape(cheek)
        require(not occupied.intersection(active), "The two cheek supports must be disjoint")
        occupied.update(active)
        shape_index=append(delta)
        names.append(target)
        if "weights" in mesh:
            mesh["weights"].append(0)
        for p in primitives:
            p["targets"].append(dict(POSITION=shape_index if p["material"]==face_id else zero_index))
        for node in doc["nodes"]:
            if node.get("mesh")==mesh_index and "weights" in node:
                node["weights"].append(0)
        yaw, yaw_radius = (47,21) if cheek=="right" else (-52,24)
        live = cheek=="right" and (side=="both" or right_live_pitch)
        pitch, pitch_radius = (23,31) if live else (5,29 if cheek=="right" else 38)
        peak=1
        if cheek=="left" and left_live_pitch:
            # The moving head points lower than the fixed calibration poses.
            # Do not expand yaw, and cap strength to match the right correction.
            pitch,pitch_radius,peak=23,40,.65
        authored[cheek]=(dict(target=target,head="J_Bip_C_Head",yaw_degrees=yaw,pitch_degrees=pitch,
                              yaw_radius_degrees=yaw_radius,pitch_radius_degrees=pitch_radius,peak_weight=peak),
                         len(active),displacement)
    doc["buffers"][0]["byteLength"]=len(raw)
    encoded=json.dumps(doc,separators=(",",":"),ensure_ascii=False).encode()
    encoded+=b" "*(-len(encoded)%4)
    mesh_bytes=struct.pack("<4sIII4s",b"glTF",2,28+len(encoded)+len(raw),len(encoded),b"JSON") + encoded + \
        struct.pack("<I4s",len(raw),b"BIN\0")+raw
    require(raw[:len(raw_base)]==raw_base, "Original binary buffers must remain byte-identical")
    file=asset_path.with_name("shino-cheek-review.vrm")
    file.write_bytes(mesh_bytes)
    manifest["runtime"].update(entry=file.name,sha256=digest(mesh_bytes))
    write(manifest_path,manifest)
    # Two descriptors reference the same changed asset. The only A/B difference is its profile.
    original_descriptor=project_path.read_bytes()
    control=with_mesh / "corrective-off.project.json"
    control.write_bytes(original_descriptor)
    profile_path = with_mesh / marker["material_profile"]["path"]
    def descriptor(bindings, filename, material_filename):
        profile=json.loads(profile_path.read_bytes())
        slot=profile["materials"][FACE]
        if len(bindings)==1:
            slot["camera_morph"]=bindings[0]
        else:
            slot["camera_morphs"]=bindings
        marker["material_profile"]=dict(path=material_filename,sha256=write(with_mesh/material_filename,profile))
        write(with_mesh/filename,project)

    descriptor([v[0] for v in authored.values()], "fate.project.json", "shino-cheek-review.material.json")
    if side=="both":
        for cheek,(binding,_,_) in authored.items():
            descriptor([binding],f"corrective-{cheek}.project.json",f"corrective-{cheek}.material.json")
        descriptor([v[0] for v in reversed(authored.values())], "corrective-reversed.project.json",
                   "corrective-reversed.material.json")
    require(original=={str(f.relative_to(source)):digest(f.read_bytes()) for f in source.rglob("*") if f.is_file()},
            "Original project changed")
    receipt=dict(source_sha=PIN,review_mesh_sha=digest(mesh_bytes),original_target_slots_preserved=before_targets,
                 original_buffer_bytes_preserved=len(raw_base),deformed_vertices=len(occupied),
                 protected_nonface_vertices_unchanged=len(protected),max_displacement_mm=max(v[2] for v in authored.values())*1000,
                 review_side=side,visual_acceptance=False)
    if side=="both":
        receipt["bindings"]={k:dict(v[0],deformed_vertices=v[1]) for k,v in authored.items()}
    else:
        binding,_,_=authored[side]
        receipt["configured_yaw_degrees"]=binding["yaw_degrees"]
        if right_live_pitch or left_live_pitch:
            receipt.update(configured_pitch_degrees=binding["pitch_degrees"],
                           configured_pitch_radius_degrees=binding["pitch_radius_degrees"])
    write(output/"authoring-receipt.json",receipt)
    print(json.dumps(receipt,indent=2))


if __name__=="__main__":
    args=argparse.ArgumentParser(description=__doc__)
    args.add_argument("street",type=Path)
    args.add_argument("output",type=Path)
    args.add_argument("--side", choices=("right", "left", "both"), default="right")
    args.add_argument("--right-live-pitch", action="store_true",
                      help="Use the right-cheek pitch envelope verified on the moving street")
    args.add_argument("--left-live-pitch", action="store_true",
                      help="Try the bounded left-cheek pitch/strength fitted to moving street poses")
    ns=args.parse_args()
    author(ns.street,ns.output,ns.side,ns.right_live_pitch,ns.left_live_pitch)
