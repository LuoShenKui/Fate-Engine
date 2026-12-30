# Explicit reviewed original Move diagnostic

This private technical-art workflow uses the existing original signed
native Motion JSON schema and `FateOriginalMotionGuard`. It does not
generate a new rig, adapt Blender scale/translation, overwrite source
motion, or sign an artist source as accepted animation.

Input is the independent keypose draft's `candidate.motion.json` and
`motion-authoring-receipt.json` (the same exact owner-original rig,
original baseline, 9 artist exposures at 12 fps and 17 native keys at
24 Hz). The signed source must be a saved original physical player
Project with that exact rig and baseline Move, existing 12 Hz
presentation, actual walk support and Jolt garment. Original Idle/Air,
other clips, complete Project data and source files remain unchanged.

1. Run the native executable with the exact artist receipt file digest:

```sh
fate_native_reviewed_original_move review \
  /private/original/physical-template.project.json \
  /private/artist/candidate.motion.json \
  /private/artist/motion-authoring-receipt.json ARTIST_RECEIPT_SHA256
```

2. Inspect the report and explicitly approve its exact `review_sha256`.
   The previous Blender receipt/native motion guard does not authorize
   this new Project revision. Apply requires a fresh private directory:

```sh
fate_native_reviewed_original_move apply \
  /private/original/physical-template.project.json \
  /private/artist/candidate.motion.json \
  /private/artist/motion-authoring-receipt.json ARTIST_RECEIPT_SHA256 \
  APPROVED_REVIEW_SHA256 /private/move-diagnostic
```

The review captures the actual native consumed closure hashes and validates
the existing signed rig/Move asset against the editor receipt. Apply replays
that review, copies only consumed private dependencies, writes a
content-addressed candidate Move JSON to the clone and invokes the existing
`NativeEditSession::PublishVerifiedDescriptor` transaction. It independently
initializes original Ozz clips/locomotion, samples original and candidate
Move at 17 phases, requires actual protected leg world matrices exact and
actual posed changes elsewhere. It cold-loads the clone and compares all
descriptor fields except Move and every other consumed dependency's exact
hash. The clone retains the original license and asset, material/identity,
Idle/Air/other clips, pose clock, walk support, Jolt material, scene/Recipe
and Fidelity. Output is atomically reserved as a fresh directory before
moving owned staging entries; failure does not overwrite prior output.

The emitted `reviewed-original-move-receipt.json` labels the result
`diagnostic_only=true`, `physical_simulation_verified=false`,
`visual_accepted=false` even after native cold-load. The signed Motion
digest is just a private content-addressed revision; no automatic production
sign-off. Actual Jolt/whole-body native orbit, support, garment topology,
rendered pose, and independent visual review remain separate. Failed physical
gate means reject the motion for product use, not lower acceptance thresholds.

Reproduce against actual private fixture with
`native/tests/native_reviewed_original_move_test.py PROJECT DRAFT_DIR CLI [PHYSICAL_HEADLESS_GATE]`.
This validates explicit approval, wrong receipt, changed payload, occupied
output, protected leg change with recomputed artist receipt, duration change,
and unchanged baseline. The optional physical headless gate is the existing
original project Jolt/cloth functional test. No private assets or visual
approval are added to this repository.

## Actual private synthetic integration evidence

The previously authored original B05/B25 keypose diagnostic had original
Move SHA `82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64`,
candidate Move SHA `7cb582b53e320ee75229b0891a51a99c2c8b8698c5228f878d226841e16dfc48`
and artist receipt SHA
`bbb54d2842058a725241d6d405584d5068c31591e30317c3c10d6a6a0420824f`.
The actual native review/apply independently cold-loaded the original
B25 physical candidate Project SHA
`5f0053fc996def3490eb743274bd614cb42cd19e0f040e0ff6b756eb1b07a8e1`,
46-file consumed closure
`b3bc3bd916645067614875708283bff4b07f90a5f81100e7e2dbbd5812fe0a8d`.
Its original root/leg world pose was protected at the sampled phases;
the actual upper-body native motion was distinct. Seven independent
motion/review rejection cases passed without mutating inputs.

Using the same actual native headless Jolt physical test for the original
and candidate produced separate identical **lower-body/cloth/support
functional CSV traces**, both exit 0, both SHA-256
`fa96a1127ab69ca21b7bb3c885625cb3424eb77ded009f3b58e266f0b508380e`.
This is **not** a claim of identical full-body animation or rendered
frames: authored upper-body poses necessarily changed. Both traces
contained 168 logical frames/336 cloth ticks, 34 pose publications,
132 moving/163 grounded, 4.125m root travel, zero pin residual, cage strain
0.118553877, mapped strain 0.168678522, min clearance 0, max displacement
0.157935381, support applied 83, and zero post-resolution contact pairs.
Strict native runtime orbit and whole-body visual acceptance remain
separate from this actual headless baseline comparison.

The strict actual software-Vulkan native orbit also passed on that exact
private candidate using the pinned 4b33244a runtime, executable SHA
`11a90a3abc9f6e763960c0c48ca1a14e609e2f8d45c6faa08a92a3fcd8021a81`.
The unchanged `verify_original_runtime_orbit.py` and
`verify_original_physical.py` completed successfully. Independent native
capture/trace receipt:

- Native runtime log:
  `76f5f97ac1f30ce8bec944acaf0c7ce9f05d0af6182c13737be08fd969cbc48c`.
- Strict orbit receipt:
  `1bb8883e0ffb2bc5c422fa44d8fe082ed2dfc8e949697c0a7cab941d7d9a8ff1`;
  physical receipt:
  `e12c7365181c5ca952fa08a9160355f639f6a6ea6502387776b8eeb08bcdd218`.
- 12 actual mono poses:
  `57ff82588db8241e3ca30daebc1d541e19b25723ea3654535ddec9b47eee6cf0`;
  24 actual binocular poses:
  `8d08cc5ef911760538100615fc089d5ffab9c37532e15c7f220e0d1e0fa4b763`.

Actual 168/336 frames/ticks, 385.0276° continuous camera sweep and
77 held-pose camera updates, zero pin and resolved contact residuals,
cage strain 0.118524373, mapped 0.168686748, clearance 0.00399182364 m;
left/right core sole slip about 0.0020001 m and edge about 0.01000004 m,
below the original unchanged 0.003 m/0.012 m limits. This is native
functional/physical and capture evidence only, not artist approval or
steady hardware FPS. The original private asset/source remains unchanged.
