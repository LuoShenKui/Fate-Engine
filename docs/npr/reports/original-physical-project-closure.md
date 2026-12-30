# Original technical-art rig: signed physical project CPU closure

This is a **functional CPU gate**, not camera/render/artistic acceptance.
The synthetic DCC head has not passed a human likeness or character-quality review.
The original physically authored rig, skirt and motions remain unchanged by the
head bridge. The private cooked project and original source assets are not included.

Enable the opt-in native test by setting
`FATE_NATIVE_TEST_ORIGINAL_PHYSICAL_CLOTH_PROJECT` to the signed cooked Project
descriptor. It exercises the existing Jolt scene/player controller, Ozz locomotion,
held 12 Hz presentation/support solver, 120 Hz garment solver, signed body alpha
mask and the renderer-equivalent CPU garment correction. Residual contacts are
independently remeasured for each displayed frame. The test rejects unsupported
profiles rather than silently replacing them. The original physical path never
calls the artistic hem displacement. The test does not cover layered cloth,
spring-enabled profiles, GPU submission, hand/clothing or full visual acceptance.

Existing V08-N05 acceptance envelope is unchanged: 168 logical frames,
336 physical steps, pin error < 0.002 m, cage and mapped strain < 0.5,
leg clearance > -0.04 m, maximum garment displacement < 0.5 m and nontrivial
reaction > 0.015 m, zero final body surface pairs every frame.

## Cloud Linux receipt

- Signed Project descriptor SHA-256:
  `78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6`
- Cooked character GLB SHA-256:
  `b7dadcf02a7a91860bc2f12f80352b33201560869dbb77fa572037c4cc40b4a4`
- Signed material profile SHA-256:
  `6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f`
- Original pinned native Jolt/Ozz/physics build baseline:
  `58f8f87`, with matching v3-expression project loader and corrected camera source.
- Actual standalone verifier SHA-256:
  `3e919146fa315d1f011811702aaec36e1d6c10987b5ca945ef9d5c6854ee6202`
- Actual per-frame trace SHA-256:
  `75c2134c3ea541acae9e8b54642018cbffb7d19546ae0c8a4af05951fb5e2e12`

| Metric | Measured |
| --- | ---: |
| Logical / physical ticks | 168 / 336 |
| Authored exposures | 34 |
| Movement ticks / grounded ticks | 132 / 163 |
| Actual root travel | 4.125 m |
| Successful support corrections | 83 |
| Cage particles / pins | 168 / 24 |
| Maximum pin error | 0 m |
| Maximum cage strain | 0.143319249 |
| Maximum mapped strain | 0.158361077 |
| Capsule clearance minimum (conservative) | >= 0 m |
| Maximum garment displacement | 0.16097112 m |
| Initial body/garment contact pairs summed over frames | 14408 |
| Final independent measured body/garment residual | 0 every frame |
| Body vertices mutated by correction | 0 every frame |

The verifier linked actual pinned Jolt and Ozz archives and the native
PhysicsWorld object. No simulated screenshots, artificial collision metrics,
or source-asset modifications were used.

A second run from the independent relocated Project returned exit 0 and a
byte-identical 170-line trace (same SHA-256 above). The checked-in nonphysical
navigation Project returned exit 1 with `unsupported Project profile`.
A nonexistent Project returned exit 1 with `signed Project load`.
The original signed descriptor and GLB SHA-256 were unchanged after execution.
