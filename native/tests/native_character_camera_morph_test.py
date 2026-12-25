#!/usr/bin/env python3
"""Check signed camera look bindings through the native project loader."""
from copy import deepcopy
from hashlib import sha256
import json
from pathlib import Path
from shutil import copyfile
import subprocess
import struct
import zlib
import sys
from tempfile import TemporaryDirectory

from native_character_morph_import_test import make_fixture, wire


def main(runtime, fixture):
    fixture = Path(fixture)
    model, binary, *_ = make_fixture(fixture / "skinned_triangle.glb")
    model["materials"] = [{"name": "Face"}]
    for primitive in model["meshes"][0]["primitives"]:
        primitive["material"] = 0
    manifest = json.loads((fixture / "navigation.asset.json").read_text())
    normal = dict(head="Root", target="Cheek 45", yaw_degrees=45, pitch_degrees=10,
                  yaw_radius_degrees=35, pitch_radius_degrees=30, peak_weight=0.8)
    with TemporaryDirectory() as folder:
        root = Path(folder)
        for item in ("navigation_ring.glb", "navigation.asset.json"):
            copyfile(fixture / item, root / item)

        def save(name, document):
            data = json.dumps(document, separators=(",", ":")).encode()
            (root / name).write_bytes(data)
            return sha256(data).hexdigest()

        save("scene.json", dict(version=1, id="camera-morph-test", steps=[]))
        save("bricks.json", dict(version=1, packages=[]))
        for label in ("legacy", "valid", "missing", "duplicate", "scope", "bad-head", "bad-weight", "overflow",
                      "both", "reverse", "list-duplicate", "list-size", "list-empty", "list-type", "ambiguous",
                      "core-valid", "core-zero", "core-bool", "core-negative", "core-extent", "core-unknown"):
            authored = deepcopy(model)
            morph = dict(normal)
            error = ""
            if label == "core-valid":
                morph.update(yaw_core_degrees=7, pitch_core_degrees=9)
            if label == "core-zero":
                morph.update(yaw_core_degrees=0, pitch_core_degrees=0)
            if label == "core-bool":
                morph["yaw_core_degrees"]=True
                error="Camera morph parameters must be numeric"
            if label == "core-negative":
                morph["pitch_core_degrees"]=-0.01
                error="Invalid camera morph"
            if label == "core-extent":
                morph["yaw_core_degrees"]=35
                error="Invalid camera morph"
            if label == "core-unknown":
                morph["unrecognized_core"]=7
                error="Unknown camera morph field"
            if label == "missing":
                morph["target"] = "absent"
                error = "unique named position target"
            if label == "duplicate":
                mesh = authored["meshes"][0]
                mesh["extras"]["targetNames"].append("Cheek 45")
                mesh["weights"].append(0)
                authored["nodes"][0]["weights"].append(0)
                for primitive in mesh["primitives"]:
                    primitive["targets"].append(dict(primitive["targets"][0]))
                error = "unique named position target"
            if label == "scope":
                # One of the primitives sharing a base stream cannot use this binding.
                authored["meshes"][0]["primitives"][1]["targets"][0].pop("POSITION")
                error = "unique named position target"
            if label == "bad-head":
                morph["head"] = "absent"
                error = "Invalid camera morph"
            if label == "bad-weight":
                morph["peak_weight"] = 1.01
                error = "Invalid camera morph"
            if label == "overflow":
                # Finite as JSON double, but not representable as the runtime float.
                morph["yaw_radius_degrees"] = 1e100
                error = "Invalid camera morph"
            if label in ("both", "reverse", "list-duplicate", "list-size", "ambiguous"):
                mesh = authored["meshes"][0]
                mesh["extras"]["targetNames"].append("Opposite cheek")
                mesh["weights"].append(0)
                authored["nodes"][0]["weights"].append(0)
                for primitive in mesh["primitives"]:
                    primitive["targets"].append(dict(primitive["targets"][0]))
            actor = wire(authored, binary)
            (root / "actor.glb").write_bytes(actor)
            manifest["runtime"] = dict(format="glb", entry="actor.glb", sha256=sha256(actor).hexdigest())
            save("actor.json", manifest)
            slot = dict(semantic="Skin", region="Face")
            if label != "legacy":
                slot["camera_morph"] = morph
            second = dict(morph, target="Opposite cheek", yaw_degrees=-45)
            if label in ("both", "reverse", "list-duplicate", "list-size", "list-empty", "list-type", "ambiguous"):
                if label != "ambiguous":
                    del slot["camera_morph"]
                slot["camera_morphs"] = {
                    "both": [morph, second], "reverse": [second, morph],
                    "list-duplicate": [morph, morph], "list-size": [morph] * 5,
                    "list-empty": [], "list-type": morph, "ambiguous": [second],
                }[label]
                error = {"list-duplicate": "Duplicate camera morph target", "ambiguous": "not both",
                         "list-empty": "one to four", "list-size": "one to four", "list-type": "one to four"}.get(label, "")
            digest = save("look.json", dict(version=1, materials=dict(Face=slot)))
            save("project.json", dict(version=1, recipe="scene.json", brick_lockfile="bricks.json",
                                     asset_manifest="navigation.asset.json",
                                     character=dict(asset_manifest="actor.json", position_meters=[0, 0, 0],
                                                    material_profile=dict(path="look.json", sha256=digest))))
            run = subprocess.run([runtime, "--check-project", str(root / "project.json")],
                                 text=True, capture_output=True, timeout=30)
            assert run.returncode == bool(error) and error in run.stdout + run.stderr, (label, run)
            if label in ("valid","core-valid","core-zero"):
                assert "4 verified camera morph primitive binding(s)" in run.stdout, run
            if label in ("both", "reverse"):
                assert "8 verified camera morph primitive binding(s)" in run.stdout, run
            if label == "legacy":
                assert "verified camera morph" not in run.stdout, run
        # Signed optional hair-art parameters use the same native project
        # entry point. Embed a deterministic opaque 2x2 RGBA mask.
        def png_chunk(tag, data):
            return struct.pack(">I",len(data))+tag+data+struct.pack(">I",zlib.crc32(tag+data)&0xffffffff)
        png=b"\x89PNG\r\n\x1a\n"
        png+=png_chunk(b"IHDR",struct.pack(">IIBBBBB",2,2,8,6,0,0,0))
        png+=png_chunk(b"IDAT",zlib.compress(bytes([0,255,255,255,255,0,0,0,255])*2))
        png+=png_chunk(b"IEND",b"")
        doc=deepcopy(model)
        raw=bytearray(binary)
        raw.extend(bytes(-len(raw)%4))
        view=len(doc["bufferViews"])
        doc["bufferViews"].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(png)))
        raw.extend(png)
        raw.extend(bytes(-len(raw)%4))
        doc["buffers"][0]["byteLength"]=len(raw)
        doc["images"]=[dict(name="art-mask",bufferView=view,mimeType="image/png")]
        actor=wire(doc,raw)
        (root/"actor.glb").write_bytes(actor)
        manifest["runtime"]=dict(format="glb",entry="actor.glb",sha256=sha256(actor).hexdigest())
        save("actor.json",manifest)
        cases=[
            ("legacy",{}, ""),
            ("anchored",{"view_response":0,"highlight_tint":[.1,.2,.3]},""),
            ("mixed",{"view_response":.4,"highlight_tint":[0,1,.5]},""),
            ("response-bool",{"view_response":True},"Hair view response must be numeric"),
            ("response-range",{"view_response":1.01},"Hair view response must be in"),
            ("response-overflow",{"view_response":1e100},"Hair view response must be in"),
            ("tint-length",{"highlight_tint":[0,1]},"Hair highlight tint requires"),
            ("tint-type",{"highlight_tint":[0,"blue",1]},"Hair highlight tint must be numeric"),
            ("tint-range",{"highlight_tint":[0,-.1,1]},"Hair highlight tint must be in"),
            ("tint-overflow",{"highlight_tint":[0,1,1e100]},"Hair highlight tint must be in"),
        ]
        for label,extras,error in cases:
            band=dict(image="art-mask",center=.68,width=.22,softness=.04,strength=.38,**extras)
            digest=save("look.json",dict(version=1,materials=dict(Face=dict(semantic="Hair",hair_band=band))))
            save("project.json",dict(version=1,recipe="scene.json",brick_lockfile="bricks.json",
                asset_manifest="navigation.asset.json",character=dict(asset_manifest="actor.json",
                position_meters=[0,0,0],material_profile=dict(path="look.json",sha256=digest))))
            run=subprocess.run([runtime,"--check-project",str(root/"project.json")],
                text=True,capture_output=True,timeout=30)
            assert run.returncode==bool(error) and error in run.stdout+run.stderr,(label,run)
        # Full signed project loading of a genuine independent author subset
        # from a small two-material mesh. Each term is a decoded vec3 stream.
        for label in ("legacy","valid","overlap","wrong-subset","missing","same-base",
                      "binary-base","binary-preserve","no-base","non-string",
                      "early-valid","early-min","early-max","early-low","early-high",
                      "early-bool","early-string","early-null","early-without-preserve",
                      "early-wrong-subset","early-binary-blink","early-binary-default"):
            doc=deepcopy(model);raw=bytearray(binary)
            def delta(values):
                raw.extend(bytes(-len(raw)%4))
                packed=struct.pack("<9f",*values)
                view=len(doc["bufferViews"])
                doc["bufferViews"].append(dict(buffer=0,byteOffset=len(raw),byteLength=len(packed)))
                raw.extend(packed)
                idx=len(doc["accessors"])
                doc["accessors"].append(dict(bufferView=view,componentType=5126,count=3,type="VEC3"))
                return {"POSITION":idx}
            # Mouth at vertex0, eyelid at vertex1. Independent authored
            # subset copies only the first exact base displacement.
            base_term=delta((.02,0,0,0,.01,0,0,0,0))
            blink_term=delta((0,0,0,0,-.02,0,0,0,0))
            keep_term=delta((.03 if label in ("wrong-subset","early-wrong-subset") else .02,0,0,
                             0,.01 if label=="overlap" else 0,0,0,0,0))
            mesh=doc["meshes"][0]
            mesh["weights"]=[0,0,0]
            mesh["extras"]["targetNames"]=["Smile","Blink","Preserve"]
            for primitive in mesh["primitives"]:
                primitive["targets"]=[base_term,blink_term,keep_term]
            doc["nodes"][0]["weights"]=[0,0,0]
            def group(name,preset,index,binary=False):
                return dict(name=name,presetName=preset,isBinary=binary,
                    binds=[dict(mesh=0,index=index,weight=100)],materialValues=[])
            doc["extensions"]={"VRM":{"blendShapeMaster":{"blendShapeGroups":[
                group("Joy","joy",0,label=="binary-base"),group("Blink","blink",1,label in ("early-binary-blink","early-binary-default")),
                group("Preserve","unknown",2,label=="binary-preserve")]}}}
            doc["extensionsUsed"]=["VRM"]
            doc["buffers"][0]["byteLength"]=len(raw)
            actor=wire(doc,raw)
            (root/"actor.glb").write_bytes(actor)
            manifest["runtime"]=dict(format="glb",entry="actor.glb",sha256=sha256(actor).hexdigest())
            save("actor.json",manifest)
            blink=dict(id="blink",period_seconds=3.0,duration_seconds=.25)
            if label not in ("legacy","early-without-preserve"):
                blink["preserve_expression"]={"missing":"unknown","same-base":"joy",
                    "non-string":True}.get(label,"custom:Preserve")
            if label.startswith("early-"):
                blink["preserve_transfer_end"]={"early-min":.25,"early-max":1.,"early-low":.249,
                    "early-high":1.01,"early-bool":True,"early-string":".55","early-null":None,
                    "early-binary-default":1.}.get(label,.55)
            facial=dict(blink=blink)
            if label!="no-base":facial["expression"]=dict(id="joy",weight=.5)
            save("project.json",dict(version=1,recipe="scene.json",brick_lockfile="bricks.json",
                asset_manifest="navigation.asset.json",character=dict(asset_manifest="actor.json",
                position_meters=[0,0,0],facial_presentation=facial)))
            run=subprocess.run([runtime,"--check-project",str(root/"project.json")],
                text=True,capture_output=True,timeout=30)
            if label in ("legacy","valid","early-valid","early-min","early-max","early-binary-default"):
                error=""
            elif label in ("no-base","non-string"):
                error="needs a continuous base"
            elif label in ("early-low","early-high"):
                error="Facial presentation value out of range"
            elif label in ("early-bool","early-string","early-null"):
                error="requires numeric values"
            elif label=="early-without-preserve":
                error="requires an exact independent preserve_expression"
            elif label=="early-binary-blink":
                error="requires continuous blink"
            else:
                error="not an exact, independent authored base subset"
            assert run.returncode==bool(error) and error in run.stdout+run.stderr,(label,run)
    print("Independent blink signed project: six valid configurations (legacy and early transfer), sixteen incorrect subset/schedule/type/range configurations rejected.")
    print("Legacy, single and ordered/reversed dual binding loaded; eleven invalid variants rejected.")
    print("Hair art legacy and valid authored response/tint loaded; seven invalid variants rejected.")


if __name__ == "__main__":
    main(*sys.argv[1:])
