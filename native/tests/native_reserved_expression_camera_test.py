"""Version 3 authored expression channels have one owner, not camera-driven aliases."""
import json
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from native_original_authored_expression_test import wire
from native_peer_expression_integration_test import sha, variant
from native_editor_doorless_play_test import stage
from native_editor_bind_character_test import add_character


def main(exe, source):
    exe, source = Path(exe).resolve(), Path(source).resolve()
    with tempfile.TemporaryDirectory(prefix="fate-expression-camera-") as td:
        project, _ = stage(Path(td), source)
        raw = variant(False)
        size = struct.unpack_from("<I", raw, 12)[0]
        doc = json.loads(raw[20:20 + size])
        # Repurpose the disjoint third triangle as a distinct camera-only
        # corrective. The two expressly owned dynamic channels remain intact.
        doc["meshes"][2]["extras"]["targetNames"][0] = "FATE_CAM_Test"
        raw = wire(doc, raw[28 + size:])
        manifest = add_character(project, "expression-camera", raw, "expression-camera.glb")
        base = json.loads(project.read_bytes())
        for name, mode in (("FATE_CAM_Test", "valid"), ("FATE_EXP_Blink", "reject"), ("FATE_EXP_Smile", "reject")):
            profile = project.parent / "characters/expression-camera.material.json"
            profile.write_text(json.dumps({"version": 1, "materials": {
                "Fate_BaseBody_Neutral": {"semantic": "Skin"}, "Fate_Original_Pleated_Skirt": {"semantic": "Cloth"},
                "Fate_Head_Skin": {"semantic": "Skin", "camera_morph": {
                    "target": name, "head": "Fate_Head", "yaw_degrees": 0, "pitch_degrees": 0,
                    "yaw_radius_degrees": 45, "pitch_radius_degrees": 45, "peak_weight": .5}}}}))
            base["character"] = {"asset_manifest": manifest, "position_meters": [1, 1, 1], "binding": "scene",
                                 "material_profile": {"path": "characters/expression-camera.material.json", "sha256": sha(profile.read_bytes())}}
            project.write_text(json.dumps(base))
            subprocess.run([str(exe), str(project), mode], check=True)


if __name__ == "__main__":
    main(*sys.argv[1:])
