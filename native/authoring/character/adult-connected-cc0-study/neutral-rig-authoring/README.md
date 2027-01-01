# Standard neutral human rig artist tool (source only)

This opt-in tool prepares an editable private DCC rig on either of the
two exact previously observed standard Base v0 .blend revisions. It
does not alter the original, supply human landmarks, automatically fit
a skeleton, run bone heat, transfer weights, retopologize, alter the
Multires stack, create facial shapes, or sign/runtime-export anything.
It is independent of the artist's face/region shaping work. The generic
Fate importer remains unconstrained by this standard-human adapter.

## Operator workflow

Use trusted local input only. Start with the exact known Base v0
workfile and its SHA (historical ed8691a6... or recovered c7814e6f...;
the recovered Multires displacement/evaluated identity was not
established). Script paths below are relative to this folder. Run
under Blender with factory startup, autoexec disabled and one thread:

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python fate_artist_standard_neutral_rig.py -- witness BASE.blend BASE_SHA

The path-free source witness binds actual raw geometry, UV, original
world matrices/parent, and Multires settings; cameras are checked
separately before/after. No asset source positions or private image
are shipped in this repository. The operator must inspect actual source
vertices and oriented loop triangles in Blender. Use the resulting
source_witness_sha256 in the plan. All positions are actual Blender
world metres. Each anchor includes an actual oriented tessellation
triangle's 3 vertex IDs, barycentric coordinates summing to one,
and its measured world surface point. The internal joint is explicit,
not inferred by the anchor or a generic template.

Plan exact fields:

- schema: fate.artist.standard-neutral-deform-rig.v1
- source_sha256, source_witness_sha256
- landmarks: list of objects with id, position_m (XYZ), anchors
  (one to eight objects each with mesh = body / eye.L / eye.R,
  triangle = exact three ordered source vertex IDs, barycentric
  three nonnegative coefficients, surface_m = actual XYZ).
- bones: list of objects with id (artist-owned stable identifier),
  role (explicit standard semantic label), parent (actual source
  bone ID or null), head and tail (landmark IDs), roll_axis_unit
  (explicit normalized perpendicular local Z direction), deform
  (boolean). See PARENTS in the pure validator for the supported
  standard-human roles and exact parent relationships. Every actual
  role is required for this first dedicated human rig only; do not
  rename the previous Fate rig or apply it to arbitrary species.
  Connected chain segments share a landmark, intentional branching
  pivots have explicit offsets, unrelated duplicate segments refuse.
  Eye centers must coincide with their own actual globe bounds center
  within the explicit 1mm guard; artist specifies gaze/roll axes.
  Root alone is a nondeforming structural ancestor and must be retained
  by any future native hierarchy review. No jaw/lids/morph controls
  are approved in this first contract. Coarse anchor-distance guards
  are not a proof of anatomy: artist checks joint locations and axes.

There is deliberately no filled human plan or weight recipe in Git.
After the artist chooses the actual landmark values, run:

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python fate_artist_standard_neutral_rig.py -- rig BASE.blend BASE_SHA PLAN.json PLAN_SHA FRESH_PRIVATE_DIR

This produces one private **nonstageable** armature draft. The rig is
editable, in front, with separate non-rendering landmark empty objects.
Their original source-backed IDs remain in explicit custom properties.
Changing a landmark/bone in Blender does not silently update the input
plan; regenerate from explicit revised operator evidence. Body groups
are created empty for actual Weight Paint, and only the two explicit
rigid eye groups are filled (each positive surface weight exactly 1,
no eye weights on body). The ordinary armature modifier is appended
after the original Multires modifier; source transforms, raw geometry,
UV, parent and camera state are preserved. No evaluated bind/pose or
Multires displacement-grid equality is claimed.

### Editable weight entry

Paint the body in a separate private copy of the generated rig draft.
No automatic influence reduction/normalization is performed. Artist
creates a separate region map:

- schema: fate.artist.standard-neutral-body-regions.v1
- plan_sha256, source_witness_sha256
- regions: list of {id, permitted_bones} with explicit adjacent
  deform-bone IDs from the corresponding anatomical support region.
- vertex_regions: exactly one region ID per raw body vertex, indexed
  by the actual source vertex index. Each region must be an actual
  connected subset of the source edge graph. Disconnected bilateral
  regions must be represented separately.

Use the pinned painted workfile and region map to extract **actual**
positive weights, never a numerical transfer:

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python fate_artist_standard_neutral_rig.py -- extract BASE.blend BASE_SHA PLAN.json PLAN_SHA PAINTED.blend PAINTED_SHA REGIONS.json REGIONS_SHA FRESH_PRIVATE_WEIGHTS.json

The extractor reopens only trusted pinned content, verifies exact
protected raw source, actual unchanged armature hierarchy/rest/axes,
landmark objects, rigid eye ownership and named body groups. It refuses
external content, unknown or invalid weights, unsupported leakage,
uncovered vertices, disconnected regions, and >4 positive influences.
It writes a fresh explicit weight JSON only, no .blend save.

Alternatively the operator may provide the same complete explicit
weight JSON independently:

- schema: fate.artist.standard-neutral-body-weights.v1
- plan_sha256, source_witness_sha256, regions as above
- vertices: one {vertex, region, influences} row per actual source
  body vertex; influences are 1–4 {bone, weight} rows with unique,
  finite positive weights summing to 1 within 1e-6.

All declared body deform joints must actually receive positive weights,
and all regions must be used. Eye/root influences in body are rejected.
Do not hide an unsupported row by removing or renormalizing it. The
weighted mode reconstructs a fresh neutral draft using only exact
operator inputs, and verifies actual Blender-assigned positive groups
against the authored data, including independently rigid eyes:

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python fate_artist_standard_neutral_rig.py -- weighted BASE.blend BASE_SHA PLAN.json PLAN_SHA WEIGHTS.json WEIGHTS_SHA FRESH_PRIVATE_DIR

No output directory is created before input/schema and actual in-memory
rig/weight validation. If save fails, output remains unapproved; a
successful draft receipt still marks art/native/cold/evaluated proof and
stageable flags false. No automatic preview launch, signing, export or
source overwrite. Independently cold reopen, render and compare one
explicit pose against actual native indexed skinning only in a subsequent
task after genuine authored operator inputs and technical review.

Pure abstract metadata fixture: python -B test_standard_neutral_rig_contract.py.
It covers exact triangle/barycentric correspondence, missing/duplicate/
stale landmarks, invalid roll axis, strict JSON, connected regions,
required weights, cross-region/eye/root leakage and invalid or >4 weights.
The toy fixture contains no human base geometry or guessed anatomical
landmarks. This source has not been exercised in Blender.

### Isolated trusted-file boundary

The command-line gate requires the exact factory/background/no-autoexec
one-thread invocation above and no loaded file before opening the source.
Before opening either source or painted derivative, the saved image inventory
is checked without appending image datablocks; only an empty built-in
Render Result is permitted after opening. Global mesh/camera/armature ownership,
animation, neutral bone state and ordinary enabled LBS settings are checked.
This is a trusted, quiescent local workfile workflow, not a sandbox for
untrusted Blender inputs. Outputs are private (fresh 0700 folder, exclusively
created 0600 JSON); no existing output is replaced. A completed save/receipt
is not an independently cold-verified result.
