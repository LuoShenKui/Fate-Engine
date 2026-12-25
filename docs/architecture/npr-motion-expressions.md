# Native motion-state facial presentation

The optional `character.facial_presentation.motion_expressions` authoring
contract binds continuous authored facial groups to the actual native
locomotion blend, not camera movement or a second animation clock. A project
without the optional object retains the existing base/blink path.

```json
{
  "expression": {"id":"joy","weight":0.12},
  "blink": {"id":"blink","period_seconds":1.5,"duration_seconds":0.25},
  "motion_expressions": {
    "moving": {"id":"angry","weight":0.10},
    "airborne": {"id":"a","weight":0.12},
    "sprinting": {"id":"a","weight":0.20}
  }
}
```

The states refer to the same Idle/Move/Air/Sprint weights computed by the
native animation mixer. Missing overrides fall back to the original base.
All expression changes publish at the authored presentation cadence, and
stop during actor hitstop. Camera, Jolt and root motion remain continuous.
A blink still uses the existing validated independent preservation rule.
An override may optionally name its own exact authored `preserve_expression`;
unvalidated combinations are refused. Binary locomotion expressions,
unknown states, nonexistent groups, duplicate blink usage, out-of-range
weights and an unsupported Sprint state are refused. The loader bounds
all possible simultaneous groups, morph terms and deformed vertices.

Editor: **Character motion preview → Motion expressions**. Enable a state
override, select a continuous authored group, set its strength, optionally
choose a verified blink-preserving subset, and save to the Project. The
original asset, animation timings, material, Recipe and pose cadence must
remain unchanged. Play evaluates the face using the real movement state.

## Acceptance gates

- Existing project without motion overrides retains original facial trace,
  actual native capture, animation, root and other regression behavior.
- CPU unit test: continuous duplicate groups merge, absent state falls back,
  blink-preserving base remains during blink, equal published samples at
  logical 60/120 Hz, held faces don't resample.
- Native signed project: valid state data loads; malformed state/group,
  binary override, out-of-bounds weight, missing locomotion, no authored
  Sprint clip, and invalid preservation are rejected.
- Actual native same-scene movement: Idle/Move/Sprint blend independently;
  all non-expression camera, pose and physics traces exact against
  original, changes only at published pose frames, real native pixels
  confirm visible face changes and return to idle. F10 remains reversible.
- Actual editor save/reopen/Play and relocated independent package are
  required before declaring feature accepted. Visual art selection and
  real device performance remain separate from code/functional acceptance.

Status: candidate implementation and CPU unit gate; native build, regression,
editor workflow and visual evidence must be recorded after execution.
