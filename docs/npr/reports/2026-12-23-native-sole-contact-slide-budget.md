# V08-N14 actual sole contact and fully planted horizontal bridge budget

The previous selected character's actual same heel/toe shoe markers over
31 consecutive supported frame pairs have p50 2.5807 mm, p95 15.8817 mm,
max 18.1524 mm. Run-knee and skin combination preserve these exactly.
At several publication boundaries the displayed ankle travels only 4 mm
horizontally, but the rendered shoe markers move 14–18 mm as the authored
ankle orientation changes. This is not a root trajectory error.
The actual shoe points were converted through evaluated ankle matrices
and actor yaw into ankle-local meters; toe coordinates were stable to
roughly 1e-7 m across paired supported frames. The heel is influenced by
the neighboring skin weights, therefore a chosen local point remains a
constraint target, not an assertion all surface points are rigid.

Current source supports a signed local contact offset, so tested midpoint
and toe contacts with the prior .24 m/s slide budget. Both real 168 routes
pass actual root/camera/cadence, 336 steps/75 exposures, strict hand/body
zero, cage/mesh .431516/.457685 and 12 image hashes. However p50 becomes
4.00 mm for both, even as p95 falls to 9.75/8.50 mm. Both fail the
predefined median-plus-p95 improvement criterion and are not selected.

New opt-in per-foot max_planted_slip_mps, range .06–.24, legacy default
.24 with no explicit descriptor field. Only uses the fully planted
horizontal bridge budget; existing release speed, vertical movement,
ankle orientation, contact offset, leg-length preservation, physical
root and visual cadence untouched. Isolated original CPU test, actual
official native build and focused support skin + editor author 2/2 pass.
The constrained toe-rotation fixture validates .12m/s gives <=2.1mm at
60Hz, invalid low/high/nonfinite rejected, plus real transaction save,
cold open and rollback with invalid .01.

Native three signed candidates same actual 168 real frames each:
- toe .12m/s: 2.0004/11.1312/13.6612 mm (P50/P95/max).
- toe .09m/s: 1.6106/13.9297/15.9234 mm.
- midpoint .12m/s: 2.2597/12.4782/13.5290 mm.
All three meet existing combined technical gates and predefined slip
threshold. Select .12 toe for better tail. Author GUI 3-decimal rounded
toe local offsets left[-.002,-.104,-.161], right[.002,-.104,-.161]
and .12 each: same 31 samples, actual P50/P95/max 2.06545/11.01457/13.72931
mm (~20% median and 31% p95 improvement); strict contact and strain pass.
The original root/camera/logic/cadence remain exact. This is a measurable
improvement, not promise of zero slip. Actual GUI cold saves and combined
air/sprint/relocated package must confirm the selected project.

Direct selected native combined air360, walk168, sprint168 all pass:
physics/camera/grounding exact; 720/336/336 Jolt steps, 103/75/75
publications, 12 raw image SHA each, no body/hand residue, no art hem.
Cage/mesh .421513/.456416, .431516/.457685, .447098/.469763, and
pin/capsule gates pass. The earlier combined 49-file relocated project
also passes actual 12 stereo pairs 24 distinct raw eye frames and 12 exact
center hashes, low/eye-level 12 actual hashes each, 168 dark/mood raw
hashes, 24 all-zero-light frames and 24 exact daylight-restored frames.
This latter multiview proof belongs to the prior combined project, not the
new slip candidate.

Actual native SDL/X11 editor set both local toe offsets and .12m/s cap,
saved only the descriptor; cold process confirmed both sets of values,
Play initialized actual Jolt garment, V/Esc returned to editor. The
restored numerical Project was float32-identical and 47 other files
byte-identical, but unchanged concise authored phase/correction numbers
were serialized as widened float32 decimals. Snapshot restore produced
all original 48 file hashes exact after editor closed. This is an
explicit authoring round-trip representation deficiency, not a claimed
byte-exact GUI restore. A preservation fix and reproduction test are
staged separately. The selected real GUI saved descriptor numerically
matches the direct variant in every field, and its independently
relocated package verification is executing.

Official native Release full 152/152, 0 failures/disabled/skips,
461.07 seconds (76 graphics/6 review). Real GUI-saved 49-file package
relocated, source hidden, all three routes' 696 actual motion frames
and all 36 sampled true raw image hashes exactly reproduce direct
selected candidate. Body/hand contact remains zero. Independently
archived native Linux package; not physical GPU or artist acceptance.

Staged representation preservation fix separately passed real isolated
compile/link and the expanded native CC0 player author test; exact
official integration and real GUI cold restore will be verified next.
