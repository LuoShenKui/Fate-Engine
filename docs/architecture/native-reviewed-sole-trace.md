# Actual reviewed rolling sole presentation trace

Optional **editor-only** QA trace for the reviewed player-only rolling contact
contract. It is separate from the old fixed heel/toe sole trace and the
existing final body geometry audit; their tests and acceptance remain intact.
A controlled CPU contact-pivot pass does not prove final running
composition or visual quality.

Use the standard original 168-frame native offscreen sole smoke, exact signed
Project, fixed 12Hz authored exposure, and explicit environment:

- `FATE_NATIVE_SMOKE_SOLE_TRACE=1`
- `FATE_NATIVE_SMOKE_SOLE_MATERIAL=<actual signed sole material>`
- `FATE_NATIVE_QA_REVIEWED_SOLE_TRACE=1`

The editor entry reads the exact loaded source descriptor (no file writes),
requires both reviewed pivot contracts, and rejects alternate geometry
comparison/pose probes or a portable bundle. The shipping player does **not**
link the trace class. The new read-only floor ray is a generic physics
query; it changes no simulation contacts, controller or poses.

## Evidence rows

Two `ReviewedSoleContract,<JSON>` rows preserve the exact signed Project,
character/material/Move SHA, signed phase window and raw contact_pivot,
ankle loaded name/index and actual indexed primitive/vertex correspondences.
The latter are verified against the signed material, rigid ankle bind
local/model positions and source offsets; never assume a Blender vertex
index is a runtime GLB index.

Each logical frame emits two `ReviewedSolePivot,<JSON>` rows, including
inactive, unplanted and failed-support rows. Fields include live/exposed
phase/weight/state, actual physical grounded/speed/sprint, actual
hitstop/turn/discontinuity, support evaluation/eligibility/applied flags,
display dt, authored publication, renderer pose revision, Jolt feet,
actor model, final published ankle model-space and world column-major
affine matrices, and actual published rigid heel/flat/toe landmark world
points. The last are independently evaluated with CharacterGpu's final
published CPU skin path; alternate expressions/camera streams/garment
overlays on those vertices or a mismatched rigid position fail closed.
No GPU readback is claimed.

For an eligible active contact, sample the **actual displayed** phase
from the signed pivot keys (live phase must also be in stance), transform
that exact ankle-local point through the actual final renderer matrix,
and query actual static upward ground surface beneath it. Ground height
comes from a read-only Jolt ray, not the padded capsule feet or a constant
guessed floor. Missing active ground is recorded null for the independent
verifier to reject; do not hide a floating/sunken contact. Support
application success is *not* a prerequisite for measuring an active
contact, otherwise failed IK could silently disappear.

For adjacent active rows the trace includes the previous local/world
point, that **same previous local point** transformed through the current
actual world ankle matrix, raw same-point delta, and current-world minus
previous-local-at-current-world migration. An independent verifier
recomputes from the matrices and signed keys:

```
same_point_motion = T_current(old_local) - T_previous(old_local)
pivot_migration   = T_current(new_local) - T_current(old_local)
raw_point_motion  = same_point_motion + pivot_migration
```

No smoothing, threshold clipping, anchor-based correction, virtual
trajectory or per-sample reset other than explicit inactive/adjacency
boundary is used. The existing 3mm core, 12mm edge, 3mm vertical gate is
evaluated separately by the independent QA verifier. No change to the
old sole trace/guard or gait admission. `ReviewedSoleTraceSummary` confirms
exactly 168 submitted logical frames and 336 side rows; absence or
incomplete trace is a structural failure, not a pass.

The existing signed diagnostic body may be used for reader/schema
positive/negative cases without accepting a different Move clip. Actual
full-run presentation acceptance requires the independently reviewed new
gait admission and actual measured final skin, Jolt60/cloth120, authored
12Hz and visual gates.

Source checkpoint only: emission and matrix/marker/ground evidence are
implemented for the editor QA path. Independent verifier, targeted
compilation, exact native trace execution and full-run admission remain
pending. No physical or visual gate is considered passed here.
