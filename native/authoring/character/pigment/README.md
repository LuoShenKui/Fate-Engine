# Fate Artist Pigment — explicitly reviewed original paint staging
Blender 4.3, bundled NumPy. A standalone artist authoring add-on, not a player-facing character, runtime shader or signed material. Geometry binder and original DCC role contract are unchanged.

## 美术工作流程
1. Install `fate_artist_pigment.py` via Blender Preferences → Add-ons → Install from Disk, enable. In the 3D View N sidebar choose **Fate Pigment**. Keep the existing **Fate Art** studio add-on for neutral geometry and stable role tagging.
2. Select an original artist source mesh tagged by Fate Art; enter exact source UV layer name (e.g. UVMap), stable material role already comes from the mesh. Input public-safe artist attribution and an original-art provenance note. Explicitly attest that these are original/approved-rights map pixels. Avoid personal names, private paths, emails or URLs you do not want in an export manifest.
3. Create an original blank canvas, or register a deliberately selected, local noninterlaced 8-bit PNG. Every registration needs separate attestation. Base color: sRGB RGBA, max 2048×2048; masks: linear opaque scalar grayscale R=G=B and A=255, max 1024×1024. The PNG's decoded channel values are used under the explicit semantic colorspace, not a scene display transform; convert nonstandard color-profile images to intended sRGB or linear data first. No tiled UV/UDIM, HDR/float, animations, or palette PNG in this version. UVs must be finite in [0,1], with full loop coverage; UV seams/overlap allowed.
4. Choose explicit map index and **Create side-by-side Texture Paint preview copy**. Add-on duplicates mesh and exact named UV layer into a separate independent preview, displays a flat image material with active image node, and offsets it to avoid source overlap. Use native Blender Texture Paint, Image Editor and manual brush work. This preserves original geometry, source material slots and role mapping. Preview copies are never geometry-staged. A guide or unrelated shader graph is not copied.
5. Inspect actual map pixels and alignment on the approved source; enter a public-safe review note and explicitly confirm current map review. Approval records exact decoded RGBA pixel digest and neutral source geometry digest, alongside UV topology fingerprint, role and node. Painting/pixel edits or neutral source geometry changes invalidate review; UV topology/role/node changes invalidate registration (remove/re-register deliberately). Review is map-level only, not character quality or dynamic-expression approval.
6. Choose a fresh output directory and export. All registered maps must be explicitly reviewed; the operator validates all, then atomically publishes `maps/*.png` and `pigment-manifest.json`. Existing directories never overwritten. Exported PNGs are reconstructed from exact quantized Blender byte-image channels and contain only required PNG chunks (+ sRGB chunk for albedo), not source filename metadata, ICC/EXIF/text or private guides. Manifest has stable source node, material role, named UV layer and fingerprint/index/active-render flag, neutral geometry digest, semantic, colorspace, size, output SHA-256, original file/pixel digests, artist attestation/provenance and reviewed current digest. No source file paths.
7. **Separate runtime material integration later:** use these draft maps and manifest after independent artistic and runtime semantic validation. Do not attach the preview material to the geometry binder. Geometry-only authoring source has its original simple canonical role material; the existing head binder intentionally rejects texture dependencies. Pigment materials are not signed or cooked by this feature.

## Semantic boundaries
- `base_color`: original sRGB RGBA albedo.
- `face_threshold_draft`, `face_protection_draft`, `face_painted_shadow_draft`: linear raw scalar author masks on HeadSkin only. Existing Fate face field uses signed R/G/B threshold/protection/painted-shadow channel assembly and role/UV0/profile parameters; this add-on does not assemble or sign those fields.
- `hair_band_draft`: linear raw scalar on HairBase/HairDetail; not a signed hair highlight profile nor view response.
- `surface_ink_draft`: linear raw artist ink mask; **NOT** Fate's signed unsigned-distance line field, half-width or thickness. A separate verified distance conversion and runtime profile are required.
- Explicit source UV layer is retained in the manifest. Do not infer UV0 conversion until actual signed binder verifies the same UV mapping.
- Character appearance, dynamic contact, animation, physical FPS, platform/device and runtime material combinations remain unverified.

## Privacy boundary and limits
Every image-empty guide in the working project (including Fate Studio local guides) is treated as private. Known identity, raw file digest and decoded pixel digest are recorded privately; exact matches are blocked, including renamed/re-encoded pixel-identical copies and a known guide copied into an original canvas after the guide object/image is removed. Only reviewed registered map data are exported. The add-on does not infer artist authorship or detect cropped/rescaled/transformed derivatives; explicit artist rights attestation and independent review remain necessary. Reference pixels, metadata, paths, guide hashes and arbitrary shader graphs do not enter the export. Authoring .blend itself can contain private local guides; do not publish a working project blindly.

## Actual synthetic integration proof
Run against the existing studio add-on and approved B04 template (fresh directory):
```
blender -b -t 2 --python-exit-code 2 --python test_artist_pigment.py -- /path/to/fate_technical_art_studio.py /path/to/fate-original-body-v01.blend /path/to/fresh-output
```
- Two synthetic role-tagged mock planes, four original synthetic maps (base color, face threshold, hair band, ink), not a character.
- Actual Texture Paint mode entered on independent preview copy; exact source material/vertices/UV unchanged; no claim of interactive brush gesture. Studio geometry export retained exactly two source meshes and zero images.
- Negative tests: same guide file bytes, renamed/re-encoded exact pixels, deleted-guide persistence and copied guide into registered canvas; missing attestation; wrong semantic role; colored mask; changed reviewed pixels; neutral geometry/UV changes; existing output directory.
- PNG exact normalized stored channel bytes verified by decoding clean exported chunks; manifest only explicit approved maps. Four clean output maps packed into **synthetic portable proof .blend**, not the original working scene. Copied proof .blend to isolated directory with no maps folder; independently reopened and actual render pixels matched exactly. See receipts and actual preview.
- No actual production pigment/character acceptance. This is technical art infrastructure.

## Offline reviewed resource assembly (separate from the Blender add-on)

Use `assemble_pigment_bundle.py` after the artist reviews the exported draft and
communicates the exact approved manifest SHA-256. The digest is a byte anchor,
not a human identity/signature or evidence the model looks good. A complete
bundle can be assembled with the standard Python library alone:

```
python3 -B assemble_pigment_bundle.py approved-draft/ fresh-resources/ \
  --manifest-sha256 <exact-approved-pigment-manifest-digest>
```

The tool verifies the exact v1 review schema, explicit origin/review records,
current file SHA and decoded RGBA review SHA, strict CRC/PNG chunks, relative
canonical map paths, no symlinks or unlisted files, bounded pixels and source UV
metadata. All maps belonging to one export node must have identical role, named
UV layer, UV statistics/fingerprint and reviewed neutral geometry hash. It does
not inspect the private authoring `.blend`, authenticate people or infer rights.
It emits only verified resource files and an unsigned receipt; a fresh output
is required, with the complete receipt published last. It never changes the
source draft, GLB, original material or saved Project.

- **Base:** clean sRGB RGBA8 copied byte-exact; requires an explicit base texture
  binding in the eventual signed GLB.
- **Face:** requires all three independently reviewed same-size grayscale maps
  for a HeadSkin node: R threshold, G protection, B painted shadow. Assemble an
  opaque linear RGBA8 PNG (max native 1 MiB). This is the authored threshold field
  used by Fate's face shader, not a geometric signed distance field. Missing
  channels block the face group instead of inventing artwork. Runtime binding
  still requires verified Face/Skin slot, unique head rig node, UV0 or the exact
  verified atlas rectangle and explicitly authored lighting/paint parameters.
- **Hair:** reviewed scalar gray PNG is copied byte-exact. Existing runtime
  `hair_band.image` requires a unique **embedded GLB image name** and explicit
  Hair slot/band parameters; an external PNG path is not that binding.
- **Ink:** only consider ordinary HairBase/HairDetail role candidates, never
  HeadSkin/EyeSurface/facial lines. The approved input must explicitly represent
  high-valued **stroke centerline seed texels**, not a filled-width/coverage mask.
  Add `--ink-centerline --ink-threshold 128 --ink-max-distance 16` only when that
  statement is true for the reviewed map (choose the actual threshold/range).
  A square 64–1024 scalar draft with some but not all seed pixels is required.
  Exact integer two-pass squared Euclidean distance to the nearest seed center
  is clamped to the declared range (integer texels 8–64) and rounded to nearest
  Gray8 on [0,255]. A broad seed mask stays broad: there is no thinning or
  inferred centerline. The output matches the existing native unsigned-distance
  PNG/CRC envelope; it is **not a signed distance field or a signed material**.
  A textured ordinary opaque/masked Hair/Cloth/Skin slot with bounded UV0,
  correct resolution/range, artist half-width (0.5 to range/4), tint and strength
  must still be explicitly bound. Protected face SDF, eye, facial layers and
  blending are excluded by the runtime contract.

Default operation refuses any blocked or incomplete group without writing an
output; `--allow-incomplete` explicitly permits independent verified resources
with a `blocked` list and `incomplete:true` receipt. For the published synthetic
artist proof, this correctly produces only base and hair: face protection and
painted-shadow reviews are missing, and the raw HeadSkin ink role is protected.
The receipt preserves each resource's source node/role/UV layer/fingerprints,
source reviewed map hashes and provenance label. An **independent** source-to-GLB
UV0 receipt still has to account for named UV selection, Blender V orientation,
seam-split vertex ordering, exact neutral geometry and material-role mapping.
A numeric array hash comparing different source/export representations is not
proof. All emitted receipts state `uv0_verified:false`,
`signed_runtime_materials:false`, `runtime_accepted:false`.

### Resource verification

```
python3 -B test_assemble_pigment_bundle.py
python3 -B test_native_resource_fixture.py /path/to/fate_native_room
```

The first runs independent synthetic pixel/negative controls, deterministic
output replay, and exact distance vs brute force. The second constructs **only
an isolated synthetic skinned triangle** with explicit UV0, embeds assembled
hair/base resources, and creates a test-only signed face/ink profile using the
existing native Project schema. It invokes the real `--check-project` entry
point on this synthetic fixture and a deliberately wrong signed ink resolution.
This compatibility proof is not a procedure that signs real artist drafts or
proves their geometry UV mapping, nor is it a rendered art/physical GPU gate.

## Explicit reviewed Face field binding (native candidate; no original mutation)

Build `fate_native_reviewed_face_field` in the existing native engine. This
first candidate revision deliberately accepts **one complete HeadSkin Face
field only**: the three reviewed scalar masks on a single named source
UV layer. It refuses incomplete bundles, mixed base/hair/ink resources,
old atlas rectangles, unverified UV0, shared/redirected material slots and
non-original or already physical actor Projects. Base and hair require a
separate explicitly reviewed GLB image mutation; ink requires its own
ordinary-surface material integration. No silently inferred material role
or old topology vertex index is used.

Use the actual geometry binder's new `receipt.json` with
`uv0_correspondence.version=1`, and its exact `character.glb`. The
binding tool compares the approved draft neutral geometry digest, named
source UV fingerprint/statistics, source object, exact node and canonical
role against the verified source-corner/export-corner correspondence
(including V flip/seam splits). Independently re-reading the actual GLB,
it verifies unique node/mesh/primitive/material use and the exact
POSITION/UV0/index stream digest. It therefore refuses even a correctly
rehashed resource whose role, source geometry or UV fingerprint is wrong.
It reassembles all three reviewed original masks byte-for-byte, not just
trusting the unsigned PNG receipt.

Use a new local review file; all three input SHA anchors must be supplied
from the independently reviewed artifacts:

```sh
python3 -B review_face_field_binding.py review \
  --draft /private/draft --draft-sha256 <approved-draft-sha256> \
  --resources /private/resources --resource-sha256 <resource-manifest-sha256> \
  --bound /private/bound --binder-sha256 <binder-receipt-sha256> \
  --project /private/editable-source/dcc-source.project.json \
  --native-cli build/fate_native_reviewed_face_field \
  --review-file /private/face-binding-review.json
```

This read-only review runs the real native Project loader with a
dependency-closure file-access gate, requires the exact bound GLB and
private original license, and records the current signed Face field
parameters and byte digests. It writes only the new review receipt.
Inspect it and deliberately approve exactly its `approval_sha256`.
Then use the same arguments with `apply` in place of `review`, plus
`--approve-review-sha256 <explicitly-approved-digest>
--output /private/new-face-field-candidate`. No automated approval flag.
A digest anchors exact bytes; it does not authenticate the identity or
rights of a reviewer or substitute for their actual visual review.

Apply recomputes the review and the actual GLB stream. The native
command copies only the consumed, exact Project closure into a new
private staging directory. It uses the existing
`NativeEditSession::ConfigureReviewedFaceFieldResource` material
revision transaction, immutable content-addressed profile and
`PublishVerifiedDescriptor` preflight on this **copy**, then cold reloads
the candidate using the original loader and verifies the exact loaded image
bytes. The previous profile/image, source Project, Recipe, GLB and all
unrelated artist lighting controls remain intact; no atlas assumption
or geometry mutation. This stage does not tune the painted-shadow
strength/tint automatically: those remain the source's explicit authored
settings. An unchanged field resource is rejected as a no-op.
The wrapper revalidates the source and approval after native staging and
publishes the candidate receipt last. Do not replace the original Project
with this candidate until independently reviewed.

The final `artist-face-field-binding-receipt.json` marks `uv0_verified`,
`signed_runtime_materials` and `native_loader_verified` true only after
those gates. `native_cook_verified`, `visual_accepted`, and `gpu_verified`
remain false. No native rendering/physical simulation, signing identity,
license proof, distribution release or final character art acceptance
is asserted. The lower-level native utility is a private candidate
transaction, not a standalone artist review: the Python wrapper and
approved binder receipt are required for source UV/pixel provenance.

### Actual synthetic integration

Run the opt-in integration on the already generated B05 original DCC
test source (six vertices, named UV), its binder output with UV receipt,
and independently staged signed editable B05 Project, from the original
physical archive proof. It invokes actual Blender Studio/Pigment operators,
resource assembly, native signed review + candidate reload; all synthetic
approval in this test is explicitly fixture-only:

```sh
python3 -B test_reviewed_face_binding.py \
  blender /private/B05/mock/source-with-uv.blend \
  /private/B05/verified-bound /private/B05/editable/dcc-source.project.json \
  build/fate_native_reviewed_face_field
```

This regression validates exact source/UV/role, actual GLB stream,
manifest and image bytes, missing channel rejection, explicit stale
approval refusal and unchanged original Project files and unrelated
material controls. The actual cloud B05 synthetic signed candidate
used bound GLB SHA `7ab06cbdf76d95139f6e6dfef1620ea193b90f9c766c30226f9d64e8770e68e4`,
assembled Face resource SHA `0d975bf9fe0db852d537e3b8a1c8db6ea9ccf3d31f20fd9fb64b21f9cee135f4`,
new native profile SHA `415691213f2cb0b2f13c516a12e0d4cfda84bf24742d0165e4b96065b535c1fb`,
and unchanged original actor GLB. It native-reviewed 43 dependency files.
This is source-to-signed-resource technical art infrastructure, not a
beautiful model or rendered visual proof.

### Original full-head Vulkan technical visual proof

The small six-vertex fixture verifies the authoring transaction, not visible
face quality. The opt-in `test_reviewed_face_visual.py` runs the same actual
source-to-signed-material chain against an independent head-rest-space copy
of the existing original B05 **2,502-vertex / 4,952-triangle** head. No new
face sculpt, private reference image or external renderer enters the test.
It verifies the actual source-to-export UV0 receipt, retains the original
face threshold (R) and protection (G) bytes exactly and introduces only a
synthetic diagnostic painted-shadow (B) mask. Both baseline and candidate
use the same explicit test-only paint strength/tint, actor GLB, Recipe,
camera and independent actor key, and source profile/control integrity.
This test intentionally restricts its automatically generated approval to
the pinned original B05 source and the independently generated synthetic
six-vertex editable archive fixture; do not substitute a user asset.

```sh
python3 -B test_reviewed_face_visual.py \
  --blender blender \
  --template /private/B05/fate-original-body-v01.blend \
  --synthetic-project /private/B05/editable/dcc-source.project.json \
  --native-cli build/fate_native_reviewed_face_field \
  --render-test build/fate_native_character_render_test \
  --output /private/new-full-head-visual-proof
```

Requires NumPy and Pillow on the test host, actual Blender and existing
Vulkan offscreen runtime. The modern renderer regression
`--reviewed-face-field CANDIDATE NEW_RAW_DIRECTORY` independently loads
both signed Projects, checks identical actor/scene/Recipe and original
signed Fidelity digests, then compares actual 640×360 RGBA framebuffers
at -45°, 0°, +45° with every saved Fidelity preset. Each case checks exact
zero-strength and face-detail-off controls, unchanged alpha, no brighter
channels, and a separate face-slot marker for unrelated pixel changes.
Face-disabled presets must remain identical; every face-enabled preset
must visibly change >100 pixels across its three views. The raw source,
candidate and region-marker frames remain local to the chosen output.

This is a technical renderer acceptance for the reviewed pigment effect,
**not** final anime appearance, model art, GPU performance, physical
simulation, or asset distribution. The original B05 head still has the
known aesthetic deficiencies; the diagnostic broad painted mask is not
an artist-designed final shadow. No private user references are included.
