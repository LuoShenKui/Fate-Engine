# Actual presented body geometry: distinct runtime QA gate

Pure `NativeCharacterMotion` Move sampling verifies authored key and midpoint
skin geometry but does not exercise the actual runtime blend, planted-foot
support correction, held exposures, art pose scale, stop transitions and
physical presentation. This optional diagnostic observes the actual primary
`CharacterGpu` published matrices immediately before the ordinary scene
submission, after existing runtime pose/physics updates. It also evaluates
body positions using the same cached or uncached CPU skin kernel as
`CharacterGpu::Update`, with exactly the renderer's published matrices.
The read-only evaluator is compiled in the renderer translation unit, not
the editor/Jolt translation unit, to retain renderer floating-point/ISA
flags (Linux renderer SSE4.2 vs editor Jolt AVX2/FMA). The existing
`Update` hot path is untouched.
It is not a GPU buffer readback, a camera-space geometry/outline test or an
artistic approval.

Only the uniquely named original body primitive is supported. The diagnostic
refuses active alternate body expression streams, body camera morph/correction,
body stream/palette mismatch, or garment overlay indices modifying the body
primitive. It does not silently substitute unmodified skin for unsupported
geometry. Face/hair/clothing, GPU shader displacement and world instance
placement are distinct scopes. It does not modify the actor, pose, physics,
scene, Project or asset. The read is in `FATE_NATIVE_EDITOR` only; no tool or
capture output path is linked into the shipping player. When disabled, no
capture storage, skin recomputation or matrix copies occur. The common guard
uses the unchanged pure-motion orientation/area arithmetic and offline BVH
thresholds, but a separate actual-runtime schema and verifier prevent an
ordinary pure-Move dump from satisfying this gate.

## Opt-in test

With a separately signed reviewed original player project (such as a private
Body-v03 diagnostic), output must be a fresh directory:

```bash
FATE_NATIVE_RENDERER=vulkan FATE_NATIVE_SMOKE_SOLE_TRACE=1 \
FATE_NATIVE_SMOKE_SOLE_MATERIAL=Fate_BaseBody_Neutral \
FATE_NATIVE_SMOKE_STREET_CAMERA=orbit-near \
FATE_NATIVE_QA_PRESENTED_BODY=/private/new-capture \
  fate_native_room --smoke-project-headless signed.project.json
blender -b --factory-startup -noaudio -t 1 --python-exit-code 2 \
  --python native/authoring/character/audit_native_skin_pose.py -- \
  --presented /private/new-capture/snapshot.json /private/new-receipt.json
```

The verifier requires all 168 submitted runtime frames, and the exact 25
snapshots covering initial idle, adjacent start/stop boundaries, ongoing
movement and the final frame. It verifies live idle/move/blend/grounded
coverage, actual adjacent held matrix/position equality, actual changes in
published matrices, exact timeline indices, finite matrices and positions,
nondecreasing renderer revision, actual signed Project/character/material/Move
identities, and separately confirmed strict full-body geometry. The timeline
fraction in this new schema is not an authored Move phase; live state/weights
are explicitly labeled live and are not claimed to be the old held pose's
blend weights. Full output is written only after the ordinary runtime smoke
checks pass and must not overwrite existing proof. Any confirmed native body
penetration, triangle inversion, low area, degeneracy or invalid normal
transport fails the strict offline gate. A geometry rejection still writes
an explicit receipt; no threshold reduction or automatic production promotion.

Optional CMake switches `FATE_NATIVE_TEST_PRESENTED_BODY_GATE=ON`,
`FATE_NATIVE_TEST_PRESENTED_BODY_PROJECT=<signed private diagnostic>`,
`FATE_NATIVE_TEST_ORIGINAL_SKIN_BLENDER=<Blender executable>` register the
serial graphics test `fate_native_original_presented_body_geometry`.
The driver rejects existing output and refuses the legacy missing signed
sole-material setup without a snapshot, rejects proof with a selected sample
removed, and verifies the player cannot create an editor diagnostic even
when the environment variable is supplied.
Source syntax checks passed for the new helper, shared pure-motion driver,
main and native session against the actual integrated compiler flags. The
shared pure geometry refactor was separately linked against immutable
9b15e70 native archives; original V03 pure Move dump and log are byte-exact
with the prior executable. The old B25 baseline/V1/V2 dumps and logs
are also byte-exact before/after, retaining actual original dump digests
`055e2fc61802fb54a9b3a60472c89bca789bbc6702ce2011a4e383d7dd4107c1`,
`2c9c6199a179404f8068c2fa3cf1586f97ee45e221b7bbe75644672f1e5ae16d`,
`2623a01dbd7f625ae9790b45cdf2f70f350e6f46ae863ead7eda1b25fd4c1ce7`.
The separate pure Move and known rejection contracts remain unchanged.
The current recorder still requires integrated
compile/link and actual 168-frame execution before function acceptance. Original pure
Move and known old B25 rejection remain independently registered.
