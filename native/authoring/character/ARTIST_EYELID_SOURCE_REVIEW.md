# Explicit original artist eyelid source review

The existing original DCC expression binder accepts the artist's exact
GLB node/target names and attaches the v3 expression semantic. It does
not establish if an independently authored new topology's eyelids
actually close, preserve local geometry, or clear the eyeball. Old
A05/A06 or historical expression identities are not correspondence for
a new sculpt. GitHub source of this tool contains no user reference
pixels or imported third-party art.

## Artist workflow (source-only; no automatic shape creation)

Start with a **new owner-original artist-authored** face retopology,
already appropriately reviewed in neutral front/45/profile views.
The Fate Face Retopology workbench marks actual aperture, orbital
support and upper/lower eyelid arcs through explicit edge cycles and
artist canthus/lid point landmarks. This review requires orbital
support to genuinely surround each eyelid aperture: walk actual
face connectivity from the aperture stopping at the support ring,
and the boundaries must be exactly those two explicit rings. Left
and right support regions must be separate.

1. Create genuinely authored relative shape key (often `Blink`) in
   Blender, with Basis matching the neutral source mesh. The direct,
   unmasked shape key must support 0→1 and be relative to Basis;
   neutral source key values all zero, no active animation/driver.
   Author the actual eyelid geometry and support, rather than
   transferring any old numeric shape rows or assuming geometric
   vertex matches.
2. Run/register `fate_artist_eyelid_review.py` in Blender. In Edit
   Mode, Vertex Select, choose the side and ordinal, select one actual
   upper and corresponding lower interior aperture vertex, mark
   pair. Repeat inner-to-outer. Every interior vertex on both arcs
   must be explicitly assigned one ordinal, both arcs have equal
   counts, and canthi/unrelated points stay unmarked. This narrowly
   supports deliberately paired artist topology. Unequal-count arcs
   are rejected; a future reviewed explicit edge interpolation
   contract (not nearest vertex or guessed correspondence) is needed.
   Pair markers are point-domain integer attributes, not bone weights.
3. Explicitly choose the **actual closed, outward-oriented editable
   eyeball collision surface** for each eye, no hidden modifiers or
   dynamic shape keys. Collision proxy ownership/size/placement must
   correspond to its actual authored aperture, not the opposite eye
   or a far/tiny proxy. This doesn't certify the proxy matches the
   final rendered iris. That remains a separate visual and projected
   coverage acceptance condition.
4. Save a new source .blend, regenerate its exact retopology
   witness (including actual new shape-key rows) with the existing
   source-only workbench, and pass its exact reviewed SHA plus
   explicit Blink/proxy object names to the new background tool.

```sh
blender -b NEW_ORIGINAL_FACE.blend --disable-autoexec -t 1 \
  --python-exit-code 2 --python fate_face_retopology_workbench.py \
  -- audit 'Artist Original Face' NEW_RETOPO_WITNESS.json

blender -b NEW_ORIGINAL_FACE.blend --disable-autoexec -t 1 \
  --python-exit-code 2 --python fate_artist_eyelid_review.py \
  -- NEW_RETOPO_WITNESS.json EXACT_WITNESS_SHA AUTHORED_BLINK_NAME \
  EXACT_LEFT_EYE_PROXY EXACT_RIGHT_EYE_PROXY NEW_BLINK_REVIEW.json
```

Review reopens exact saved source with embedded scripts disabled,
verifies SHA before/after, independently recomputes the retopology
witness, and writes a new receipt only on success. It does not mutate
source or use another face identity, export GLB, change signed project
or infer shape/bone names.

## Actual sampled geometry conditions

- Each explicit orbit opening neutral pair gap ≥ .08 of that eye's
  actual rest canthus width, monotonically non-increasing through
  nine sampled weights 0,.125,…,1. Maximum endpoint pair gap ≤ .04
  canthus width. This is a 3D paired aperture closure test, **not**
  a projected iris/lid cover test or aesthetic approval.
- Actual source reviewed triangulation at every sampled weight:
  minimum area ratio ≥ .15 and relative orientation dot > 0.
  No mutation of unrelated outside-orbital source rows. The narrow
  Blink key itself changes actual geometry. Cheek/squint secondary
  art outside the selected orbital region belongs to a separate
  explicit expression review, not an unreviewed Blink exception.
- Actual eye proxy triangles closed, connected, single manifold
  vertex fans, consistent outward orientation, positive volume,
  distinct owners; proxy center nearer its declared eye than the
  other eye, at most twice actual canthus width away, and maximum
  bounding diameter between .5 and 3 times canthus width.
- Per sample, actual source orbital triangles and independently
  specified actual eyeball proxy triangles must have zero BVH
  intersections. Every actual orbital vertex must remain outside
  the proxy with nearest signed clearance ≥ .0001 canthus width.
  This is sampled surface clearance against the provided source
  proxy only; no claim of continuous-time clearance, skin/rig motion
  clearance, or a true rendered eye-mask coverage result.

The source receipt explicitly leaves artistic acceptance, projected
iris/lid coverage, continuous animation clearance, rig binding,
native export and signed-project creation false. It is a bounded
new-topology production-facing artist check, not a substitute for
actual Blink quality, new semantic/native binding, signed profile
review, multi-view runtime and physics tests.

## Actual Blender regression (synthetic source, not character art)

First actual structural fixture reused a small cut grid-cell diamond
and correctly failed triangle compression/reversal at Blink .5.
Rejected that fixture, did not lower the .15 area/orientation gate.
Second independent fixture explicitly authored concentric outer
orbital support and inner aperture rings, plus correct deformation-
aware triangles adjacent to both canthi. Actual Basis/Blink Blender
shape keys and two independent closed outward eye sphere meshes.
Used actual edit-mode mark-pair operator for all three ordered
upper/lower pairs per eye. This is a planar topology/shape fixture,
not a character, visual benchmark or generated replacement art.

Actual Blender 4.3.2 positive: nine shape samples and nine actual
per-eye intersection/clearance samples, 16 actual orbital triangles
per eye, six total explicit closure pairs. Min triangle-area ratio
.5719323839562591; min orientation .9999998807907104; minimum
signed eyeball clearance .0023682981154706795 m both eyes; zero
actual triangle crossings. Largest neutral paired gap/width .8333324,
largest endpoint .03333390. No source gate lowered.

Seven meaningful actual negatives independently fail:
missing pair, unrelated marked row, unrelated shape change, incomplete
closure, actual intersecting eyeball triangle at neutral, swapped
eyeball proxy ownership, and wrong Basis target. Negative runs
recompute the current source witness to exercise actual checks rather
than simply fall over stale hash. Separate cold CLI digest-negative
also rejects an incorrect witness SHA with no output file.

Actual synthetic .blend SHA
`ce3e888937dba424e35beb6e1ef2d17c496c000ef0b26705ac849e3368d271ae`;
source retopo witness file SHA
`18779ca50d978af548d96abbe87bc8e2e9da50ce2604bfb309a09e5857eda827`;
actual positive/7-negative receipt SHA
`9b113015750faaee59d54f968796b697e9830d71116117ae1dac4de3e6be68b3`.
Actual independent exact cold review receipt SHA
`2aeec8aa393ced7d1e34cd12b08943aec89fa3100c45d0a8a1dd34e4f3a6783e`.
Cold result matches every actual positive field, with exact source
and retopo witness-file SHA added. Source bytes unchanged after
both independent review and incorrect-digest no-write run.

Run actual synthetic fixture without any private art or downloaded model:

```sh
mkdir NEW_OUTPUT
blender -b --disable-autoexec -t 1 --python-exit-code 2 \
  --python native/tests/test_artist_eyelid_review.py -- NEW_OUTPUT
```

This source-only fixture/test is separate from extension 0.5 and does
not alter any existing canonical module, native loader or binding.

## Final connected skin neutral-LBS opt-in (source-only)

The original modifier-free head-patch workflow above remains unchanged. A final artist-authored one-piece Head/Neck/Body skin instead has an **interior** shared Head↔Neck material boundary and an ordinary neutral Armature modifier. Its actual final topology cannot be reviewed using a stale detached head (or by pretending its neck is still open). This narrow opt-in connects the existing final connected-source capture to the existing Retopo and Eyelid Review, with no new UI, geometry, rig transfer or native/artist approval.

First create a saved actual connected source witness with the existing `capture_connected_skin_source.py`, using exact source .blend and mapping digests. In the same final skin source, mark the actual artist neck_join ring; it must exactly equal the real interior Head↔Neck material seam, and other intentional boundaries must remain explicit eye/oral apertures. Mark every existing orbital/support/landmark and actual Blink pair as before. Use a separate fresh factory background CLI, explicit no-autoexec, no Auto Pack and canonical trusted local inputs:

```sh
blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python fate_face_retopology_workbench.py -- audit_connected SOURCE.blend SOURCE_SHA SOURCE_OBJECT MAPPING.json MAPPING_SHA CONNECTED_WITNESS.json CONNECTED_WITNESS_SHA NEW_RETOPO_RECEIPT.json

blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python fate_artist_eyelid_review.py -- connected SOURCE.blend SOURCE_SHA EXACT_RETOPO_RECEIPT.json RETOPO_SHA BLINK_KEY EYE_PROXY_L EYE_PROXY_R MAPPING.json MAPPING_SHA CONNECTED_WITNESS.json CONNECTED_WITNESS_SHA NEW_BLINK_RECEIPT.json
```

The exact actual connected witness is independently recaptured from the same immutable source through the existing exporter source-only witness validation/ordinary-LBS checks. This refuses DQ, envelopes, masked/multi LBS, B-bones, nonneutral actual rig, hidden constraints/animation/ref or unsupported source ownership. The actual named Head-Neck material perimeter must equal the explicitly marked interior neck_join cycle. Existing topology, eye/lip/landmark, paired closure, all-source triangle area/orientation, proxy BVH and clearance thresholds are unchanged. The actual neutral Armature depsgraph is independently checked against the raw authored source at neutral and each of the nine existing relative Blink shape samples: exact oriented evaluated triangle topology (unstable tessellation needs a separately reviewed fixed topology), all vertices within 1 micrometre of the independent raw shape row, no source save, actual Blink value restored even on refusal. Connected opt-in collision proxies are explicitly independent unparented static local meshes with no constraints, animation/drivers, shape keys or modifiers. Both actual evaluated proxy world transforms/oriented triangle geometry must equal raw collision inputs and remain exact at every sampled Blink and after restoration, preventing stale BVH clearance. This is neutral-rig shape sampling, not actual moving-rig/native runtime, render coverage, production skin or beauty approval. Old head-patch CLI cannot silently admit a connected rig; connected witness requires explicit opt-in same source/mapping/witness.

Planned actual regression, not yet executed:

```sh
python3 native/tests/test_connected_neutral_eyelid_review.py --blender /usr/bin/blender --output NEW_SYNTHETIC_OUTPUT
```

The fixture reuses the existing actual independent synthetic paired-lid head test (including its existing positive/negative checks), adds simple explicit connected neck/body role closure only for the technical fixture, actual ordinary neutral deform rig, and the existing closed eye proxies. It tests the final connected-source witness and independent actual nine sampled Blender LBS evaluations, mismatch of the selected neck seam, DQ, posed rig, actual constrained collision proxy, stale actual connected witness, stale retopo witness, and the old profile's refusal. No actual character or private reference input.
