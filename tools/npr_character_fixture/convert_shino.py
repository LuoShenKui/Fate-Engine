# SPDX-License-Identifier: MPL-2.0
"""Blender-only fixture conversion: a pinned CC0 VRM to FBX and slot data."""
from hashlib import sha256
from pathlib import Path
import json
import struct
import sys
import tempfile

import bpy

SOURCE_SHA = {
    "1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5",
    "7768b02572aa596de48382c86f8bff0cd1320ab07a2c0df20d254eceff0f39b3",
}
# This is a reviewed, exact per-asset mapping, not a name heuristic used by the renderer.
SLOTS = {
    "F00_000_00_EyeExtra_01_EYE": ("Eye", "", False),
    "F00_000_00_EyeHighlight_00_EYE": ("Eye", "", False),
    "F00_000_00_EyeIris_00_EYE": ("Eye", "", False),
    "F00_000_00_EyeWhite_00_EYE": ("Eye", "", False),
    "F00_000_00_Face_00_SKIN": ("Skin", "Face", True),
    "F00_000_00_FaceBrow_00_FACE": ("Generic", "Line", False),
    "F00_000_00_FaceEyelash_00_FACE": ("Generic", "Line", False),
    "F00_000_00_FaceEyeline_00_FACE": ("Generic", "Line", False),
    "F00_000_00_FaceMouth_00_FACE": ("Skin", "Face", False),
    "F00_000_Hair_00_HAIR_01": ("Hair", "", True),
    "F00_000_Hair_00_HAIR_02": ("Hair", "", True),
    "F00_000_HairBack_00_HAIR": ("Hair", "", True),
    "F00_001_01_AccessoryNeck_01_CLOTH": ("Cloth", "Accessory", True),
    "F00_001_01_Body_00_SKIN": ("Skin", "", True),
    "F00_001_01_Bottoms_01_CLOTH": ("Cloth", "", True),
    "F00_001_01_Shoes_01_CLOTH": ("Cloth", "", True),
    "F00_001_01_Tops_01_CLOTH": ("Cloth", "", True),
}


def metrics(objects):
    meshes = [o for o in objects if o.type == "MESH" and o.parent and o.parent.type == "ARMATURE"]
    armatures = [o for o in objects if o.type == "ARMATURE"]
    return {
        "rigs": len(armatures),
        "bones": sum(len(o.data.bones) for o in armatures),
        "parts": len(meshes),
        "faces": sum(len(o.data.polygons) for o in meshes),
        "morphs": sum(max(0, len(o.data.shape_keys.key_blocks) - 1) for o in meshes if o.data.shape_keys),
        "slots": sum(len(o.material_slots) for o in meshes),
    }


def convert(source, output):
    if output.exists() or not output.parent.is_dir():
        raise ValueError("Fixture output must be a new directory inside an existing parent.")
    data = source.read_bytes()
    src_hash = sha256(data).hexdigest()
    if src_hash not in SOURCE_SHA or data[:4] != b"glTF":
        raise ValueError("Not a verified Shino fixture.")
    length = struct.unpack_from("<I", data, 12)[0]
    obj = json.loads(data[20:20 + length])
    meta = obj["extensions"]["VRM"]["meta"]
    if (meta["title"], meta["licenseName"]) != ("Sendagaya Shino", "CC0"):
        raise ValueError("Unexpected attribution or license.")
    materials = {m["name"]: m for m in obj["materials"]}
    if set(materials) != set(SLOTS):
        raise ValueError("Authored material mapping is incomplete.")
    with tempfile.TemporaryDirectory() as tmp:
        src = Path(tmp) / "character.glb"
        src.write_bytes(data)
        bpy.ops.wm.read_factory_settings(use_empty=True)
        bpy.ops.import_scene.gltf(filepath=str(src))
    meshes = [o for o in bpy.data.objects if o.type == "MESH" and o.parent and o.parent.type == "ARMATURE"]
    arm = next(o for o in bpy.data.objects if o.type == "ARMATURE")
    # The importer adds a helper mesh for bone display. Never export the helper.
    bpy.ops.object.select_all(action="DESELECT")
    arm.select_set(True)
    bpy.context.view_layer.objects.active = arm
    for o in meshes:
        o.select_set(True)
    before = metrics([arm, *meshes])
    if before["parts"] != 3 or before["slots"] != len(SLOTS) or before["morphs"] < 1:
        raise ValueError(f"Unexpected rig structure: {before}")
    output.mkdir()
    table = []
    binary_offset = 28 + length
    for i, (name, (semantic, region, outline)) in enumerate(SLOTS.items()):
        raw = materials[name]
        slot_id = f"FateSlot{i:02d}"
        bpy.data.materials[name].name = slot_id
        base = raw["pbrMetallicRoughness"]
        image_id = obj["textures"][base["baseColorTexture"]["index"]]["source"]
        image = obj["images"][image_id]
        view = obj["bufferViews"][image["bufferView"]]
        ofs = binary_offset + view.get("byteOffset", 0)
        extension = {"image/jpeg": ".jpg", "image/png": ".png"}[image["mimeType"]]
        tex = slot_id + extension
        (output / tex).write_bytes(data[ofs:ofs + view["byteLength"]])
        alpha = raw.get("alphaMode", "OPAQUE")
        table.append(dict(id=slot_id, source=name, semantic=semantic, region=region, outline=outline,
                          texture=tex, baseColor=base.get("baseColorFactor", [1, 1, 1, 1]),
                          cutoff=0 if alpha == "OPAQUE" else (raw.get("alphaCutoff", .5) if alpha == "MASK" else .43)))
    fbx = output / "ShinoFixture.fbx"
    bpy.ops.export_scene.fbx(filepath=str(fbx), use_selection=True, object_types={"MESH", "ARMATURE"},
                             axis_forward="-Z", axis_up="Y", add_leaf_bones=False,
                             bake_anim=False, use_mesh_modifiers=False, path_mode="STRIP")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.fbx(filepath=str(fbx), use_anim=False)
    after = metrics(bpy.data.objects)
    if after != before or set(m.name for m in bpy.data.materials) != {s["id"] for s in table}:
        raise ValueError(f"FBX round-trip changed rig, faces or slots: {before} -> {after}")
    result = dict(schemaVersion=1, name=meta["title"], license="CC0-1.0",
                  source="https://vroid.pixiv.help/hc/en-us/articles/360013482714-Sendagaya-Shino",
                  sourceSha256=src_hash, fbxSha256=sha256(fbx.read_bytes()).hexdigest(),
                  blenderVersion=bpy.app.version_string, roundTrip=after, slots=table)
    (output / "Slots.json").write_text(json.dumps(result, indent=2) + "\n", encoding="utf-8")
    print(json.dumps(after))


if __name__ == "__main__":
    src, dst = (Path(x).resolve() for x in sys.argv[sys.argv.index("--") + 1:])
    convert(src, dst)
