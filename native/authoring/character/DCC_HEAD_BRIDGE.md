# Explicit rigid-head authoring bridge v1

This is the first bounded bridge from independently sculpted Blender
head/face art into the original Fate skin, material role and v3 authored
expression contracts. It does **not** design another character, generate a
new skeleton, assume old mesh vertex correspondence, or approve visual
quality. The synthetic test deliberately replaces a 2,502-vertex head with
six hand-authored vertices on two disjoint triangles, not a product asset.

## Usage (Blender 4.3.2)

```sh
blender -b -t 1 --python-exit-code 2 --python native/authoring/character/bind_original_dcc_head.py -- \
  /path/to/original-rig-template.blend /path/to/independent-source.blend \
  /path/to/explicit-mapping.json /path/to/new-output-directory
```

Mapping version 1:

```json
{
  "version": 1,
  "meshes": [
    {
      "source_object": "ArtistFace",
      "export_node": "Fate_Head_Base_v01",
      "replace_existing": true,
      "material_role": "HeadSkin",
      "source_to_head_rest": [
        [1, 0, 0, 0],
        [0, 1, 0, 0],
        [0, 0, 1, 0],
        [0, 0, 0, 1]
      ]
    }
  ],
  "expressions": {
    "blink": [{"node": "Fate_Head_Base_v01", "authored_target": "Original_Blink"}],
    "smile": [{"node": "Fate_Head_Base_v01", "authored_target": "Original_Smile"}]
  }
}
```

The expressions field is optional and selects the already-existing v3
binding path. Actual expression shape names in the linked source .blend
remain intact; only exported GLB semantic names are canonicalized.

The row-major matrix is **from the source mesh's local coordinates into
the existing Blender Fate_Head bone's rest-local coordinate frame**. It is
not a screen-space transform or a world-space pose. The bridge bakes
`rig.data.bones["Fate_Head"].matrix_local @ source_to_head_rest` over the
base and every actual shape-key coordinate, then parents the unchanged
topology to the original rig with explicit unit rigid-head weights.
If a studio has already positioned artist objects in template rig-local
space, the correct mapping is
`head_rest_frame.inverse @ artist_object_to_template_rig`.
For an identity template armature world matrix, this becomes
`head_rest_frame.inverse @ source_object.matrix_world`.
No source object scene transform is silently applied by the bridge.

Only positive uniform similarities (explicit scale, rotation and offset)
are admitted. The initial radius envelope is 0.65 m in head rest space,
and invalid/zero-area bound geometry is rejected. Replacing a node is
explicit: an existing target must already be a replaceable rigid-head
mesh, no dependents, and have the same canonical material role. Original
body, outfit and armature nodes cannot be replaced through this bridge.
Unknown names, duplicate nodes, nonrigged retained mesh, parent/modifier/
constraint ambiguity, non-neutral or non-Basis-relative shape keys and
multi-slot source meshes fail closed. Mesh topology and source assets
remain separate.

### Material roles

This first tool explicitly assigns the original **template** named role
material, not the source material graph/paint. Its single source material
slot is declared as one semantic role. A source texture image dependency
is rejected rather than smuggling private reference/pigment pixels into a
role-only artifact. Textured materials, custom normal art, multi-material
splits, physical hair, surface contacts, full head/neck seam fitting and
more general skinning remain separate technical-art work.

| MaterialRole | Canonical material slot |
| --- | --- |
| HeadSkin | Fate_Head_Skin |
| EyeSurface | Fate_Eye_Surface |
| EyeInk | Fate_Eyelid_Ink |
| Brow | Fate_Brow |
| MouthInk | Fate_Mouth_Ink |
| HairBase | Fate_Hair_Base |
| HairDetail | Fate_Hair_Detail |

The source can be a separately saved Blender library with named objects;
no scene or camera references are required. The bridge appends only the
listed source objects, validates actual neutral/rotated depsgraph geometry
and each shape endpoint, leaves the template rig rest hierarchy and source
files intact, and saves a new `character.blend`, preflighted `character.glb`
and `receipt.json` in the exclusively requested output directory. The JSON
contains hashes, exact mapping, pose errors, role/vertex counts and
explicit non-acceptance flags. This is not a signed Project or engine
build. A legitimate candidate must still be bound to a reviewed signed
material profile and native Project, with real motion/physics/contact,
NPR render and artistic acceptance.

## Reproduce the actual integration

First reproduce the original B04 template using existing scripts:

```sh
blender -b -t 2 --python native/authoring/character/generate_fate_head.py -- /tmp/fate-head
blender -b -t 2 --python native/authoring/character/generate_fate_body.py -- /tmp/fate-head/fate-original-head-v01.blend /tmp/fate-body
blender -b -t 2 --python native/authoring/character/author_original_outfit.py -- /tmp/fate-body/fate-original-body-v01.blend /tmp/fate-outfit
blender -b -t 1 --python-exit-code 2 --python native/tests/make_original_dcc_head_fixture.py -- /tmp/fate-new-head-fixture
blender -b -t 1 --python-exit-code 2 --python native/authoring/character/bind_original_dcc_head.py -- \
  /tmp/fate-outfit/fate-original-body-v01.blend /tmp/fate-new-head-fixture/source.blend \
  /tmp/fate-new-head-fixture/mapping.json /tmp/fate-new-head-fixture/bridged
```

Configure the normal original native build with the additional opt-in
fixture arguments:
`-DFATE_NATIVE_TEST_DCC_HEAD_TEMPLATE_BLEND=/tmp/fate-outfit/fate-original-body-v01.blend`
and
`-DFATE_NATIVE_TEST_DCC_HEAD_TEMPLATE_GLB=/tmp/fate-outfit/fate-original-body-v01.glb`.
Both paths and Blender are required only when enabling this CTest.
The `fate_native_original_dcc_head_bridge_test` executable links the
existing native project library. CTest
`fate_native_original_dcc_head_bridge` recreates the synthetic source,
runs Blender directly, tests the actual GLB loader/Cook, and rejects bad
inputs without writing an output.

## Actual cloud targeted evidence (2026-12-31 China time)

The original dress fixture GLB reproduced the known B04 SHA-256
`0882f55b1737a81336904d19f6a6d32d1b7312a8f7c1280a5486566b40409f74`.
Blender 4.3.2 generated an independent test mesh of six vertices with
one static control and authored blink/smile. The bridge replaced only
the old 2,502-vertex head and used a nonidentity .5-scale, proper rotation
and rest-bone offset. All 38 Blender rest bones retained their matrices.
Actual Blender depsgraph maximum neutral position error was zero,
rotated head error 2.60770320892334e-8 m, and each actual static, blink and
smile shape endpoint error zero. Output GLB SHA-256 was
`acf2bc306367d694c1cf9f4e4b23fadf6a5297f4a9186b715a9831014594896d`
after export and v3 binding. Its structural check passed (42 meshes/
81 nodes/one skin, two authored expression binds; no visual claims).

The actual native C++20 loader/Cook proof compiled and linked with pinned
cgltf, Ozz JSON and PicoSHA2 headers. It verified the original GLB skeleton
inverse binds, local/world rest hierarchy, and all 41 retained mesh streams,
indices, weights, material-role names and morph deltas exactly unchanged.
The new head had six exported vertices and only Fate_Head weights with
canonical HeadSkin. Native Cook/reload preserved all 12 mixed authored
expression states, all actual positions/normals/joints/weights exactly,
with 17 moved vertex samples. It did not rerun the full native scene,
signed physical Project cook, native graphics or art approval. No mock
binary or production art is added to the repository: the recipe/test
regenerates the synthetic fixture from source.

The actual optional integration driver also ran all nine fail-closed input
cases: reflection, nonuniform scale, wrong role, body replacement,
nonexistent source, false replacement, mapped outside the head envelope,
occupied destination and appended source image dependency. Every negative
returned nonzero, wrote no candidate directory (or preserved the occupied
one byte-exact), and the two original authoring files remained unchanged.

Cross-agent studio contract test: an independently exported two-mesh
synthetic library with HeadSkin/EyeSurface role tags initially omitted the
explicit expression mapping; the actual bridge attached the meshes and
then correctly rejected the unbound Original_Blink without creating an
output. A separate copy of its mapping declaring
`"expressions":{"blink":[{"node":"Fate_StudioMockHead","authored_target":"Original_Blink"}]}`
passed Blender bind/pose/export and structural preflight with 44 meshes,
83 nodes, one skin and one authored expression binding. Output GLB SHA-256
`63cdfb58afa29054f05153c7eb597465cb9c1510ca1f6bf811aa7671ab00c4d5`.
This cross-team proof verifies the studio export manifest/rigging/preflight
interface only; the independent replacement proof above is the targeted
native loader/Cook test. Neither synthetic mesh set represents accepted
production art.

## Verified source UV0 correspondence (v1, geometry only)

The bridge also emits `receipt.json.uv0_correspondence` with version 1,
the exact final GLB SHA-256 and one record per explicitly bound mesh.
This is not a pigment/material revision, license attestation, artist
acceptance, or signed runtime approval. Older receipts without this
object and geometry-only records with `status: no-source-uv` or
`unverified` must not authorize any runtime pigment mapping.

A `verified` record identifies the exact source object, export node,
canonical MaterialRole/material name, source neutral geometry SHA-256,
exact named UV layer (same fingerprint and statistics algorithm as
the pigment draft), and actual GLB node/mesh/primitive/material indices.
The bridge collects source loops before binding and checks their UV
fingerprint after baking; it triangulates the bound copy and compares
the oriented triangle corner tuples (actual transformed position,
actual UV) to the final GLB triangle streams. Blender's default Y-up
conversion and glTF top-left UV convention are applied explicitly
(`x,z,-y,u,1-v`, rounded to float32). Cyclic ordering is accepted;
reversed winding, omitted or extra triangles, or altered UV/position
do not certify. A unique matching UV chart is required; multiple
equivalent source charts or duplicate coincident triangle corners
cannot certify. The binder does not assume same source/export vertex
numbers or the active render layer is necessarily TEXCOORD_0.

Receipt `split_source_vertex_count` counts source vertices with more
than one exported vertex among matched triangle corners (e.g. UV seams
or other export splits). `triangle_correspondence_sha256` hashes
the source triangle count as big-endian u32 followed by sorted
source-loop triples and matching exported vertex triples (six
big-endian u32 per source triangle). `export_stream_sha256` hashes
export vertex count and index count as two big-endian u32, then each
POSITION xyz + TEXCOORD_0 uv as five big-endian float32 in vertex
order, then each draw index as big-endian u32. Regenerate this receipt
by replaying the same source/mapping/template with Blender rather than
editing it; downstream reviewed pigment import must pin the entire
receipt, mapping, source and actual GLB digests, verify the named
source fingerprints/role and independently check runtime stream bytes.

Legacy meshes without source UVs remain valid for geometry-only
intake. Unsupported UV encodings, absent or ambiguous UV0 charts
are explicitly unverified instead of silently assuming UV0.
There is no private-reference upload, automatic conversion of paint
or signing operation. The optional synthetic Blender/native regression
includes seven source vertices, two split source vertices, three
triangles and nine actual exported vertices. It independently calls
the artist pigment fingerprint functions and checks the exact
correspondence receipt against the final GLB. It tests changed UV,
position, reversed winding, canonical material mismatch, wrong source
UV and ambiguous UV layer; original rig/body/shape-preservation tests
remain enabled. This fixture is not accepted art.
