#!/usr/bin/env python3
"""Actual VRM metadata in the existing synthetic mesh/material split fixture."""
import copy
from pathlib import Path
import subprocess
import sys
import tempfile
from native_character_morph_import_test import make_fixture, wire


def group(name, preset, weight, **extra):
    return dict(name=name, presetName=preset, binds=[dict(mesh=0, index=0, weight=weight)],
                materialValues=[], **extra)


def main(exe, source):
    base, payload, *_ = make_fixture(source)
    groups = [
        group("Smile", "joy", 50),
        group("Blink", "blink", 75, isBinary=True),
        group("Accent", "unknown", 25),
        dict(name="Material", presetName="fun", binds=[dict(mesh=0, index=0, weight=100)],
             materialValues=[dict(materialName="test", propertyName="_Color", targetValue=[1, 1, 1, 1])]),
        dict(name="Neutral", presetName="neutral", binds=[], materialValues=[]),
    ]
    with tempfile.TemporaryDirectory() as folder:
        for case in ("valid", "missing", "bad-index", "bad-mesh", "fractional-index", "weight",
                     "duplicate-group", "duplicate-bind", "non-bool", "negative-index"):
            doc = copy.deepcopy(base)
            authored = copy.deepcopy(groups)
            if case == "bad-index":
                authored[0]["binds"][0]["index"] = 1
            elif case == "bad-mesh":
                authored[0]["binds"][0]["mesh"] = 123
            elif case == "fractional-index":
                authored[0]["binds"][0]["index"] = .5
            elif case == "weight":
                authored[0]["binds"][0]["weight"] = 101
            elif case == "duplicate-group":
                authored.append(copy.deepcopy(authored[0]))
            elif case == "duplicate-bind":
                authored[0]["binds"].append(copy.deepcopy(authored[0]["binds"][0]))
            elif case == "non-bool":
                authored[1]["isBinary"] = 1
            elif case == "negative-index":
                authored[0]["binds"][0]["index"] = -1
            if case != "missing":
                doc["extensions"] = {"VRM": {"blendShapeMaster": {"blendShapeGroups": authored}}}
                doc["extensionsUsed"] = ["VRM"]
            path = Path(folder, case + ".vrm")
            path.write_bytes(wire(doc, payload))
            subprocess.run([exe, path, "--expression" if case == "valid" else "--no-expressions"],
                           check=True)
    print("VRM authored mesh-local groups, shared material splits, binary/saturated mix, unsupported material groups, and malformed/missing metadata passed.")


if __name__ == "__main__":
    main(*sys.argv[1:])
