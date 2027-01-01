# Actual official CC0 base-mesh rig inventory

## Result: no transferable rig or skin weights

Blender Studio/community Human Base Meshes v1.4.1 (CC0) was inspected
in one read-only Blender 4.3.2 background run (one thread, factory startup,
autoexec disabled). The archive human-base-meshes-bundle-v1.4.1.zip has
SHA256 811f43accbb31a88266d932f8f5563b2d13586fca0ba2693aad1f5fe582b3515.
The sole extracted human_base_meshes_bundle.blend has SHA256
3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137.
These are the same official bytes used for the standard Base v0 anatomy
study. The source hash was identical before and after the run.

Actual library metadata read requested **every** object in the library,
rather than only the previously selected female body and eyes. 407
names were requested and 407 objects loaded: 382 mesh objects, 25
cameras, zero armature objects and zero armature datablocks. Zero
meshes had any vertex group or positive skin weight; zero ARMATURE
modifiers existed. The 135 objects named GEO-skeletion.* are separate
anatomical skeletal meshes, not deformation bones or a rig. No save,
render, animation or mesh mutation was performed. Actual run exit 0.

Only two objects have the target 10,582 vertices and 10,590 polygons.
The exact female raw vertex/ordered polygon witness is unchanged from
the previous source derivative. The male has the same counts but
different actual vertex/ordered polygon and UV digests.

| Actual object | Geometry SHA256 | UVMap SHA256 | Skin |
|---|---|---|---|
| GEO-body_female_realistic | 993306f67641f3a0ec6c78c43dba95aa6e0fa9857961c7d0ff03001253dae1fc | dc30037c7833fa4976ce245f457f5a78ed933251b5034086c457f11aaec9b6f9 | Multires only; zero weights/groups |
| GEO-body_male_realistic | cbd2dc4cf36ce5080cc76b2cddbc213e18b3aa035efc72b5a6760efe8e2745f8 | 52ee0352d48084c79d03d70419bed730c2ebe581788f283872622bbf97e7a99f | Multires only; zero weights/groups |

Both female eye objects are separately parented to the female body,
each 546 vertices and 544 faces, unweighted with no modifier.
This is not an independent eye-joint rig. The upstream skeletal mesh
may serve only as anatomical reference after explicit artist fit
to the female body, not as an assumed weight/rig source.

## Evidence and limits

- Actual read-only inventory script SHA256:
  97a942875f0cbdd8f8015af7853d9c7534c2423de5d284b7cd337c8d7eba5bc5.
- Actual raw inventory log SHA256:
  3fde6778aa0d2d80dd50487ccd392dd2ce58464a8b95a36cbb2039548dc0c939.
- Path-free aggregate: actual-cc0-official-rig-inventory.json, SHA256
  d8a66634258e4dd037cc8dc3ed499a39305c4894283ccde1d043ec39f80681ae.

The metadata script verified upstream SHA before/after, appended all
library object names with bpy.data.libraries.load(link=False),
inspected types, armature datablock names/modifier targets, actual
positive vertex-group weights, and exact raw geometry/UV rows for
every object with target counts. Hashes represent sorted compact
JSON of actual local vertex coordinates and polygon index arrays,
or actual UV corner pairs by UV layer. No private image, body
coordinates, .blend or original user reference are published.

**No reusable rig exists in this official archive.** Vertex count,
skeletal-looking geometry, and thumbnail names provide no basis for
implicit weights, rest matrices or bone correspondence. Do not transfer
the old Fate 38-bone rest or morph indices. This is a negative rig
inventory, not rejection of the anatomy base, nor visual, animation,
Creator, cloth, native runtime or production acceptance.
