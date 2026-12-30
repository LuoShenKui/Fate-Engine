# Original face design reset: artist sculpt, retopology and semantic witness

A05 is a technically verified continuous sewn original topology but
visually rejected. A06 direct bridge sculpt also visibly failed.
Neither is a production face. Further moving old vertex rows is not a
credible way to fix the face, since these rows already encode the wrong
volume, jaw transition, lip profile and orbital structure.

## Independently verified construction references (private study only)

- Blender Studio/community [Human Base Meshes v1.4.1](https://www.blender.org/download/demo-files/)
  is publicly offered as **CC0**. The actual official mirror ZIP
  (downloaded privately, not imported into Fate) SHA256
  `811f43accbb31a88266d932f8f5563b2d13586fca0ba2693aad1f5fe582b3515`.
  Actual stock source .blend SHA256
  `3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137`.
  Blender 4.3.2 with auto-execution disabled confirms actual artist
  objects `GEO-head_stylized` (4,118 vertices, 4,134 faces),
  `Head - Generic Topology` (318 vertices, 316 faces, example shape
  keys), and actual realistic animation head (3,242 vertices, 3,234
  faces). The actual licensed mesh/official topology thumbnail is a
  construction benchmark, **not anime design**, and no geometry,
  texture, code, image or numeric correspondence is copied into Fate.
  Its surface illustrates explicit concentric orbital flow, alar/nose
  and lip regions, and a continuous curved jaw/neck. Compare construction
  with original A05's triangulated sewn geometry: a set of broad
  inherited face rows and newly stitched lower bridge.
- The original artist MarFab's publicly indexed [Anime Head Base Mesh](https://sketchfab.com/3d-models/anime-head-base-mesh-1ea515cbdb1f411b9cdc60ed214a61ac)
  describes sculpting in ZBrush and retopologizing in Blender; the
  search index displays CC Attribution. The provider page could not
  be independently opened for full-license/file verification, so
  **no download or asset inspection** and no asset-use recommendation.
  It is only corroboration of sculpt-then-retopo as an anime workflow.
- [Julien Kaspar, Blender Studio, stylized production head sculpting](https://studio.blender.org/training/stylized-character-workflow/5d3a1c494980f083715e40ed/)
  and [facial retopology refinements](https://studio.blender.org/training/stylized-character-workflow/5e54088c8faf011a381510e5/)
  describe distinct sculpt, expression-test and topology stages.
  The tutorials are references; tutorial files were not downloaded.

The private owner three-view reference is the **sole aesthetic
benchmark**. Actual independent source/front/profile review found the
original face aperture broader and taller relative to pupil spacing,
too large an iris proportional to aperture, broad jaw at the mouth and
a visibly receding chin relative to the lips. Its profile needs
continuous forehead→bridge→tip→philtrum→lips→supported chin→neck, not
a texture line masquerading as facial geometry. A05 and A06 were
visually rejected because sewing did not give that connected *shape*.
Do not put the previous technical poses or the CC0 western-stylized
shape ahead of the owner's aesthetic design.

## Two artist-controlled surfaces, not another generated head

1. In the existing Fate Technical Art Studio, set private front,
   three-quarter and profile image crops and calibrated camera frame.
   Retain old owner-original source as a hidden read-only comparison.
   Start a new local editable sculpt object and author the volumes
   directly in Blender (Grab, Clay Strips, Smooth, mask and mirror).
   Sculpt the face and neck together; establish brow, orbit, cheek,
   nose, mouth, chin and side/back skull masses before local details.
   Independently author actual eyelid aperture and eyeball, iris,
   nasolabial/lip shape, ears and separate hair, rather than bake
   front-only landmarks into a math profile. Use a removable mirror
   during blockout, then deliberately review natural asymmetry.
2. Render neutral clay and lit source at matched front / 45 / profile
   first. Compare with the private three-view reference. Reject bad
   apparent anatomy *before* weighting/running hundreds of poses.
   A beautiful neutral sculpt remains mandatory, not an automatic
   pass from any source topology count.
3. Build a second, **new original** animation mesh against the
   approved artist sculpt via Blender poly build/snapping/retopology
   and subdivision-aware loop placement. No initial identity
   vertex numbering or old procedural generator. Retain actual
   orbit/lid, broad nose and mouth loops and continuous jaw support
   with an explicit open neck attachment ring. Keep independent
   appropriately authored triangulation only where justified.
   Apply chosen evaluated modifiers to a separate editable review
   revision; do not hide an unreviewed modifier stack in the witness.
4. Use the new Fate Face Retopology panel on the local source mesh
   (standalone run through Blender Text Editor or registered through
   the Fate extension). In **Edge Select** mode select a simple closed
   actual edge loop and mark its semantic role. Required: left/right
   eye apertures, left/right orbital support, nose support, mouth
   support, jaw support, neck join. If an open mouth cavity exists,
   explicitly mark its mouth aperture too. The aperture and neck
   loops must exactly partition every actual open boundary. Distinct
   supports are interior, rather than invented old IDs or a globally
   disconnected sleeve. Recall a marked role by selecting its saved
   edge cycle.
5. In **Vertex Select** mode mark actual inner/outer canthi and
   upper/lower lid points for both eye openings, nose tip, mouth
   corners, chin and jaw angles. The witness verifies the two lid
   arcs from explicit artist points, plus corner/jaw loop membership.
   Marks are descriptive semantic ownership, not inferred topology
   indices or automatic pose generation. After an edit, re-review
   all persistent labels; any malformed loop is rejected.
6. Object Mode > Check authored topology. This checks raw editable
   local source; connected manifold surface, valid triangle/quad
   faces, one vertex-link fan, consistent winding, no hidden
   disconnected component or unmarked open edge. It does **not**
   confirm watertight physically sewn neck, sculpt aesthetic,
   collision clearance, self-intersection or UV suitability;
   separate actual source/native gates remain mandatory.

Create an immutable source-only witness from a separately saved
artist .blend (new destination, no source edits):

```sh
blender -b NEW_ORIGINAL_FACE.blend --disable-autoexec -t 1 \
  --python-exit-code 2 --python fate_face_retopology_workbench.py \
  -- audit 'Artist Original Face' NEW_TOPOLOGY_WITNESS.json
```

The witness records source .blend SHA, exact local geometry/face
rows and object transform hash, explicit edge cycles and landmark
rows, derived upper/lower eyelid paths, UV layer hashes, named
skin-row and actual shape-key row hashes. It intentionally marks
visual, expression, rig, export and signing **not verified**. A user
can edit in Blender directly and regenerate a new witness. A topology
change invalidates old witness; labels must be reviewed anew. This
never copies a benchmark mesh or writes an existing project.

## New topology -> Fate native handoff (not implemented admission)

A genuinely new original face has no automatic correspondence to
old B05 v3, A05, or F02. Existing rigid-head binder, original numeric
shape indices and signed Face field UV receipts must not be accepted
as proof of a different mesh.

- Artist-approved source revision + exact witness digest and explicit
  owner-only original provenance; bind explicit actual semantic mesh
  roles (HeadSkin, lid/iris, mouth, hair, neck/body seam) and canonical
  skeleton names/rest. Choose authored neck join and an independent
  versioned matching boundary witness; if semantic pieces duplicate
  edges, exact position/norm/weight/morph rows at each seam.
- Review actual named bone weights and genuine new blink/smile and
  identity shapes against the actual editable mesh. Transfer via
  explicit artist-reviewed correspondence and actual source/target
  rows only when the author deliberately chooses to transfer;
  nearest old vertex, old target indices, and implied inherited
  approval are forbidden. No new endpoint correspondence can be
  synthesized by this workbench.
- Review stable new UV0 and actual source→export correspondence,
  reauthor face threshold/protection, line pigments and iris
  masks on the approved new UV. No old pigment fingerprints
  silently reused. Separate exact skin/identity/shape/UV contract
  and native renderer material review.
- Actual same-pose native 360°/stereo captures, native expression
  coverage and source posed full-contact/area/reversal tests, plus
  selected lower-body physical contact/Cook if shared geometry
  changed. Pose/geometry passing is independent from artistic
  acceptance. No current native signing or default choice.

This workbench assists a skilled artist; it is not an autonomous
artist and does not claim the ability to generate the requested
beautiful character from the current bad topology.

## Actual Blender regression (source-only)

First actual edit-mode test exposed an edge-selection recall failure
after adding custom data layers; fixed by capturing stable local edge
and vertex index rows before modifying those layers, and checking exact
selected edge set on recall. Actual second Blender 4.3.2 test exited 0:
eight exact edge cycles, 14 landmark marks and two explicitly derived
eyelid arcs per eye, all marked by actual edit-mode operators on a
synthetic 830-quad structural grid. Its topology passes as a **fixture,
not artwork**. Actual negatives reject an incomplete eye cycle, invalid
nose edge label and duplicate chin landmark. Actual selected original
A05 source (4,968 vertices; 9,884 triangles and one rig modifier)
rejects as an unevaluated modifier source; actual appended independent
CC0 head (4,118 vertices, 4,098 quads and 36 triangles) passes the
raw mesh structural checks but correctly rejects absent explicit
owner-original artist labels. Neither reference is adopted or signed.

Actual source fixture .blend SHA
`c7e1107b2e1dbe79c08776ab264607d272542754021b693e74c5bd5102e989a7`.
Actual synthetic/negative/independent-diagnostic receipt SHA
`c33cfff09c2ea6268e736cc169de7a83e46afb5dac08783b89d5147b7c8ff66e`.
Cold reopen source-only witness is a distinct check. Private upstream
asset, source receipt, actual screenshots/reference remain private.

A further actual regression made private source/CC0 diagnostics optional:
the synthetic structural operator test can run with just a new output
directory. Optional actual source and CC0 files verified again; on
the isolated appended A05 object, clearing its modifier in memory
also reaches the missing explicit artist-label rejection, validating
raw source topology rather than merely failing on its rig modifier.
Neither actual file was edited. Final fixture source SHA
`626c08436876d5f42e3f12aa42e5eeb1b3c877e3ae22f29ca2b4eceb97ed0d76`
and optional-diagnostics actual receipt SHA
`f5c3924f0736f597c4273eb4d825a2b7a4669704abb2b24d0daf3c418e7b1a6e`.

First independent cold witness rejected the saved valid fixture because
Blender 4.3.2 reported its freshly loaded source as dirty. It was not
a pass. Corrected the CLI to enforce background execution and explicitly
reopen the exact saved path with embedded scripts disabled, rechecking
source bytes before/after, rather than using the unreliable dirty flag.
Actual independent corrected cold reopen **passed**: witness exactly
matches every prior actual synthetic receipt field, with the exact
saved source file SHA newly added. Cold witness SHA
`310399a1516cfe64b2fc56c2394f9164a93ed4d527ab4417a7a0c32686d6bcd2`.
No visual/rig/native/sign acceptance.
