# Independent connected skin material-split preflight

The existing `preflight_original_sewn_skin.py` already verifies exact oriented manifold role boundaries, skin rows, normals and morph deltas for the old original B05/B25 repair. Its `inspect` additionally assumes the original old node/target catalog, unchanged lower garment collision triangles and exact old eye-adjacent corners. Do not use that old repair scope to admit a genuinely independent adult base topology. This wrapper reuses `rows`, `boundary`, `seam` and their strict exported seam limits. It adds actual **one connected source mesh → exported material-split corner correspondence**, without old numeric vertex indices, a new runtime schema, a replacement engine, or automatic signing.

## Source authoring (not a product admission)

Create a deliberately rigged and reviewed connected skin mesh in Blender. It must have one local editable identity-space mesh parented to one identity-space armature, only the explicit Armature modifier, a single named active render UV layer and three distinct skin material slots. Source vertices are actually shared by ID, with unique canonical positions; independent touching shells cannot be declared connected merely through a positional weld. Separate eyes, eyelashes, garment and hair remain independent assets outside this skin witness. Use the original deform rig names, normalized named weights at most four per vertex, neutral Basis-relative unmasked shape keys; no transfer or automatic rigging is provided. This bounded review rejects an unrigged anatomy study, nonidentity/export transforms, unapplied modifiers or unsupported target attributes. Native rest matrices, actual poses and skin/collision admission remain a separate reviewed stage.

Mapping JSON explicitly declares the selected source object, rig, UV layer, intended three material→export node roles and expected aperture topology. Example (names illustrative, use exact author-owned names):

```json
{
  "schema": 1,
  "source_object": "OriginalConnectedSkin",
  "rig_object": "OriginalDeformRig",
  "uv_layer": "SkinUV",
  "roles": {
    "head": {"node": "Fate_Head_Skin_Export", "material": "Fate_Head_Skin"},
    "neck": {"node": "Fate_Neck_Skin_Export", "material": "Fate_Neck_Skin"},
    "body": {"node": "Fate_Body_Skin_Export", "material": "Fate_BaseBody_Neutral"}
  },
  "apertures": {
    "eye_aperture_L": {"topology": "closed", "reason": "Reviewed closed skin with separate eye surface; later pose review required"},
    "eye_aperture_R": {"topology": "closed", "reason": "Same as left"},
    "mouth_aperture": {"topology": "closed", "reason": "Reviewed closed neutral lip topology; oral interior and pose admission separate"}
  }
}
```

A genuinely open aperture instead uses `topology: open`, with an explicit artist edge cycle using the existing retopology workbench's `FATE_RETOPO_eye_aperture_L`, `_R`, or `FATE_RETOPO_mouth_aperture` EDGE/INT tags. Closed or open source policies are both legitimate when explicitly authored and later visually/physically reviewed; do not copy Shino's hole sizes or counts. The complete source union boundary must equal the exact declared open aperture edge loops, with no hidden holes. Head↔Neck and Neck↔Body must each have one exact coincident oppositely wound seam ring. No direct head↔body contact or unrelated neck/body boundary is silently accepted.

```sh
blender -b --factory-startup --disable-autoexec -t 1 --python-exit-code 2 \
  --python native/authoring/character/capture_connected_skin_source.py -- \
  SOURCE.blend SOURCE_SHA256 mapping.json MAPPING_SHA256 fresh-private-witness.json
python -B native/authoring/character/verify_connected_skin_split.py \
  --witness fresh-private-witness.json --witness-sha256 EXACT_WITNESS_SHA256 \
  --glb reviewed-split.glb --glb-sha256 EXACT_GLB_SHA256
```

The capture command writes one fresh owner-private witness with exact source/mapping hashes and actual triangulated rows (do not publish private source geometry). It neither splits nor exports an asset. The second command reads an independently exported GLB and prints a bounded diagnostic. Each actual role must have one identity-space mesh/material primitive on the same named exported skin palette. The verifier rederives source IDs using exact float32 positions, checks every oriented triangle and every actual UV0 corner, base corner normal, named skin weight and all POSITION morph deltas, including arbitrary vertex duplication at UV/material seams. Missing target channels are legal only when every source row in that role is exactly zero. Source-to-export tolerances: UV component 2e-7; source normal component 1e-4 (Blender custom-normal representation); named weight 1e-7; morph delta 1e-7. Exported role seam normals retain the existing stricter 1e-6 and opposite winding/complete manifold checks. No numerical old ID assumption.

This is a source/export topology and semantic row preflight only. It does **not** admit independently authored changes to native identity owner catalogs, rest/inverse-bind matrices, lower physical body/garment cage metadata, actual expression contact, rendering qualities, or native Cook. Those gates are unchanged. The tested original runtime remains untouched. No external reference asset enters the product.

## Evidence

`fate_native_connected_skin_split_preflight` runs ordinary repository-owned synthetic GLB tests (no private files). Actual positive cases: closed connected source, intentionally open three-loop source with arbitrary corner splits, and zero-only dynamic target omission in unrelated roles. Negative cases include wrong UV/normal/weight/morph row, seam-normal mismatch below source tolerance but beyond seam tolerance, wrong role, changed position, reversed/omitted triangle, duplicate mesh owner, changed joint name, source coincident distinct vertices, missing aperture, wrongly assigned role, unknown weight bone and stale input digest. The source fixture stays unchanged; no signing or actual native runtime claim.


### Actual Blender split-normal representation caveat (synthetic only)

The separate Blender 4.3.2 test fixture `create_connected_skin_capture_fixture.py` made a true connected source with 62 vertices and 117 triangles (three explicitly open synthetic apertures), saved a workfile, and exported a separately created role-split GLB via Blender's real glTF exporter. The actual cold `capture_connected_skin_source.py` read that saved source successfully. The **unmodified Blender GLB was correctly refused**: its custom normals differed from the actual source by up to 0.0001681281 per component, with both exported role seams exceeding the existing 1e-6 normal tolerance. Source-to-export tolerance remained 1e-4. See `docs/architecture/evidence/connected-skin-actual-blender-rejection.json` for exact source/GLB/witness hashes and measured failure.

A separate fixture-only diagnostic `repair_connected_skin_synthetic_normals.py` rederived the actual oriented triangle/corner mapping. Every actual exported index mapped to exactly one source corner normal (Head 171, Neck 72, Body 108); no ambiguity or added topology. It appended those exact source normal rows into **a new GLB**, changed only the three explicit NORMAL accessor links, and independently reversed the allowed JSON changes to prove every other document field and the entire old binary prefix exact. The original Blender GLB and source remained unchanged. Native source preflight then passed both 12-edge/12-vertex oriented seams, all exact source positions, UV0, named weights, morph deltas and corner normals (all measured component errors zero), union retaining nine expected aperture edges. Two independent CPU invocations emitted byte-identical diagnostic GLBs and matching proof. See `docs/architecture/evidence/connected-skin-synthetic-normal-preservation.json`.

This corrected byte-patched **synthetic** GLB is not the unmodified Blender export, not artist acceptance, not a generic production repair or automatic signing. The helper explicitly refuses non-synthetic source objects. A future real connected-character exporter needs a separately reviewed exact corner-normal preservation/normalization path with independently verified output before native identity/rest rig, cloth, pose and Cook admission. Never lower the seam or source tolerances to hide an exporter discrepancy.
