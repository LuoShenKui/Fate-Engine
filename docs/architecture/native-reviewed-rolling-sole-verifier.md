# Independent reviewed rolling sole contact gate

This gate is separate from the existing original fixed heel/toe verification and from
body skin, cloth, raster and visual acceptance. No actual new running motion has been
admitted by this change. The registered CTest is synthetic CPU sensitivity only.

For a new reviewed Move, the editor-only 168-frame native smoke must produce two
signed reviewed contracts, all 336 final presented foot rows and its completion
summary. The verifier independently hashes the actual Project, runtime GLB, Move
and material bytes, resolves the ankle by a unique actual signed glTF node name,
and verifies the signed phase, correction bounds, local landmarks and contact keys.
It rejects unknown contract fields, missing/duplicate/reordered frame rows, missing
ground measurements, unwalkable normals, forged matrices/points, forged previous
point diagnostics, silent held-exposure changes, and inactive correction.

For two consecutive active samples with local points p0,p1 and actual final displayed
transforms T0,T1, the observed adjacent displacement is T1(p1)-T0(p0). Only the
same-pose migration T1(p1)-T1(p0) may be subtracted. Thus genuine same-point motion
T1(p0)-T0(p0) remains. The verifier never excludes an active row merely because
the solver did not apply a correction. It independently checks the renderer's
published indexed rigid marker coordinates against the reviewed ankle affine.
Coordinate serialization agreement (2 µm) and marker provenance agreement
(0.512 mm, native admission tolerance 0.51 mm) are not physical error allowances.

Acceptance retains 3 mm core horizontal slip, 12 mm stance edge slip, and 3 mm
vertical error against actual ground; ≥25 core adjacent samples on each side,
actual held exposure and local pivot change are mandatory. The signed stance owns
its half-open phase interval; live and displayed phases must both be active,
and both adjacent phases must be inside the 2×fade core margin for the core gate.
No tolerance was added to the physical limits.

Actual candidate procedure (editor binary, original native smoke, owner-private
signed input; do not publish project bytes or pixels):

```sh
FATE_NATIVE_QA_REVIEWED_SOLE_TRACE=1 \
FATE_NATIVE_SMOKE_SOLE_TRACE=1 \
FATE_NATIVE_SMOKE_SOLE_MATERIAL=Fate_BaseBody_Neutral \
  ./fate_native_room --smoke-project-headless SIGNED_REVIEWED_PROJECT > runtime.log
python3 native/authoring/character/verify_reviewed_rolling_sole.py \
  SIGNED_REVIEWED_PROJECT runtime.log new-receipt.json
```

A physical failure writes its measured receipt and returns nonzero; structural
or provenance rejection returns nonzero without a misleading acceptance receipt.
A successful sole-contact result alone cannot sign a new run: separately pass
the final presented whole-body mesh, Jolt cloth/support, 360° pose/stereo and
artistic review gates. The editor diagnostic must not appear in the shipping player.

Actual CPU test command:
```sh
python3 -B native/tests/native_reviewed_rolling_sole_verifier_test.py
```
Exit 0, log SHA256
`6e7c630b4b7716877d0157cfaafd51d15b54fb7e4ee464dc021efe537257b285`.
The synthetic stationary transform with >12 mm raw local migration passes; genuine
4 mm core, 13 mm edge, and 4 mm vertical errors fail. Negative trace cases include
forged local/world points, matrices, marker positions, same-point evidence, time,
missing ground, held samples, deleted/duplicated frames, missing completion, false
eligibility, inactive correction and tampered signed Move bytes. This is not an
actual native data result; no production or visual approval.

## Prepared actual old Move diagnostic (not new gait admission)

The read-only signed contract verifier independently accepted a private
clone of the original V03 Project with both reviewed pivot contracts
explicitly opted in. Existing 49 files, V03 model SHA and signed original
Move bytes stay unchanged; only a separate diagnostic descriptor switches
the old fixed support offsets to reviewed landmark/phase data. The
diagnostic descriptor SHA-256 is
`2dc102f405cdc6ba480d167972505c70108daf4fc3443933f5df44c9b1b4d5aa`.
The unmodified original legacy descriptor is rejected by the independent
reviewed reader for missing reviewed contracts, and a private stale-Move
negative descriptor is rejected for mismatch of its exact signed digest.
The reproducible private fixture staging source is
`native/tests/stage_reviewed_rolling_sole_diagnostic.py`.
Actual linked editor trace and contact output have not run yet: the old
gait can legitimately fail the new measured rolling contact gate.

## Direct old-Move execution diagnostic (not a CTest pass)

The known Body-v03 original Move is deliberately not a reviewed new run.
`native/tests/stage_reviewed_rolling_sole_diagnostic.py` clones its exact
private signed asset and creates a reviewed-pivot diagnostic descriptor plus
one stale Move digest negative. It preserves every original source file.
Use the matching staging receipt with
`native/tests/run_reviewed_rolling_sole_diagnostic.py` and the exact archived
editor, player, and companion Rust kernel SHA-256 values (see `--help`).
The direct runner insists on a fresh private output directory outside staged
inputs, validates all binary and fixture hashes, strips ambient QA/smoke
flags, retains the native logs and independent receipt, and separately checks:

- editor legacy offset project refuses reviewed tracing without emitting rows;
- stale Move digest refuses before any trace;
- actual reviewed editor native smoke completes 168 submissions, two signed
  contracts, 336 pivot rows and one complete summary;
- independent verifier binds all data and measures unchanged contact limits;
- shipping player runs the same diagnostic with the QA flag but emits no
  editor-only reviewed sole rows.

A classified execution receipt differentiates native/structural refusal
(exit 2), complete actual structurally valid trace with failed contact
(exit 1), and strict contact pass (exit 0). Even exit 0 is not motion admission,
skin/cloth/360° or artistic acceptance. Raw logs remain owner-private; nothing
automatically enters an acceptance CTest or production project.

Initial driver preflight: Python AST and help path succeeded. Actual wrong
archived binary SHA was refused before launching any native GPU process or
creating an output directory. Log SHA256
`3c579277712739a2e7017a53e5620d6dc1df023e5d3842b76c023b7892f532a2`.
Actual native execution is pending the next linked editor/player.
