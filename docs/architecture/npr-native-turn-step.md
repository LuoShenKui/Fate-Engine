# Native directional turn-step animation (N107)

The original Native Runtime and Ozz locomotion stack remain the sole runtime path. The optional feature supplements (not replaces) fixed-tick turn drive, pose cadence, physics, and rendering.

## Authoring contract

- A player-bound locomotion descriptor with an explicit `locomotion_turn_drive` may bind two signed motion references, `locomotion.turn_positive` and `locomotion.turn_negative`.
- Both clips are mandatory together; both must verify against the real rig and have equal durations in 0.15–0.8 seconds. Direction means signed world yaw, not model forward convention. An absent pair retains the original behavior.
- The native turn clock consumes current fixed-step input intent. Large direction changes (at least 120°) enter the directional one-shot. Smaller turns use ordinary locomotion. A blend envelope enters and leaves the sample; cancellation releases instead of restarting indefinitely. Jump, sprint, input release, target change, hitstop and reset have explicit handling.
- Ozz samples an additional local-space layer without changing ordinary four-state public gait weights or its clock. The dedicated animation temporarily owns leg support; ordinary support corrections must not overwrite its authored feet. Mandatory cloth, garment, hand, and shape checks remain active.
- The original project stager follows both signed Turn references, and rejects orphan or missing references, preserving relocation.

The tested candidate is derived from the signed CC0 Shino rig and the existing movement tracks. It is not a general-purpose automatic animation generator and does not guarantee a hand-drawn look. The signed candidate's support trajectory is authored to match the original project's controlled 180° route. New movement authored at other speeds, other skeletons or arbitrary camera/movement styles needs independent validation. An editor workflow must preserve the dependencies between turn clips, rig, Idle/Move sources and turn-drive policy.

## Evidence

Runtime SHA `ada399df4759431f4d18936c429f92f5b62cab0212c8d46acb15744bead60633`. Four registered focused tests compile/pass. The old configuration runs all 168 logical frames and 336 cloth steps unchanged; all 32 captured native raw frames are exact, as are pose/cloth/camera traces.

Initial integrated positive clip has two intersecting shoe frames (17,18; 138,121 triangle pairs). Rejected; no contact threshold lowered. Offline signed-rig FK reproduces both exact pair counts with the same native contact detector. A ball-of-foot support rotation and revised swing path removes both hits at the actual native surface. The refined clip has 25 keys/0.4 seconds, verified FK residual <0.1mm, peak neighboring local angle 24.91°, min ankle separation 0.124m and unchanged local endpoints. Negative direction generated separately.

Actual two-direction native runs: each 168 logical frames / 336 cloth steps; first48 raw frames verified, all garment/hand/layer/outer/art gates zero rejection or residual, shoe surface 0/168 each (270 triangles per side, positive control detects intersections). Refined positive original input/camera/root/other actor exact; 3 extra publication samples are verified intermediate gait values with all other samples unchanged. Negative positive-direction baseline has different heading by design. This conservative surface audit does not measure volume containment.
- Refined positive raw SHA `1471db1f61f252eb6e5eaf6c161cf12f7110f1343ddbe070792048d599620d1f`.
- Negative raw SHA `309e8c08477c665510c0d25bd49c00f6e73da84037bd82c4333f59e232e53ec2`.
- Near-ground per-frame foot-point displacement P95 over frames 12–23: baseline 198.61mm (32 samples), refined positive 76.59mm (17), negative 43.81mm (16). Counts differ because an authored lifted foot can leave the contact sampling window. Not a comparable full stance-slip guarantee or artist acceptance.

A full regression, small-turn control, staged package replay, and native editor authoring must be verified separately. The final product, actual M4/Windows device, and animation artist sign-off remain open.

## Final technical baseline

- Full Linux Release **178/178** registered tests: individual passing JUnit receipts on the exact runtime noted above, zero failure/skip in accepted receipts. Test 92's initial run was interrupted by temporary storage exhaustion; the failed receipt was retained, space recovered by archiving the separately verified bundle, then the identical runtime passed the exact retest. This was segmented verification, not a single uninterrupted run.
- The relocated 58-entry signed bundle, original project path hidden during execution, reproduces all 168 logical /336 cloth frames, 48 actual native image hashes, and 21 categories of dynamic traces exactly. Source restored afterwards; archive retains every signed file and runtime.
- Small 45-degree turn does not trigger the directional one-shot. A real 168/336 run with the pair and a second run without it have exact pose/physics/cloth/camera/gait traces, 32 native frames and shoe audit. Both exhibit the same pre-existing stop-phase shoe-surface intersections at frames 146 (26 pairs) and 148 (6); this is an outstanding product defect, explicitly not accepted as a finished small turn. Correcting that separate motion transition is the next task.
- No physical-device or final visual/product acceptance is claimed.
