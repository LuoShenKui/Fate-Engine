# NPR97 — Single-consumption deferred presented cloth ticks

## Failure path contract

NPR96 establishes signed presentation-aligned cloth collision for the
supported player locomotion composition, including independent package
and 172 formal tests. Review of its deferred tick path found that an
unsuccessful advancement could retain the pending vector. The later
fallback then might consume its already-advanced prefix again. This is
an error-path reliability issue, not evidence that the accepted normal
NPR96 route had incorrect time.

The pending batch is now moved out before any call. A rejected callback
returns failure immediately, leaving no pending batch for a retry. A
successful earlier prefix cannot be advanced twice, later unexecuted
ticks cannot leak into another exposure, and a partially failed batch
does not publish a newly advanced garment. Existing physics failure
reporting is preserved; this is not a claim of rollback of a solver's
internal state. Existing 60Hz player/120Hz cloth scheduling and the
signed opt-in material semantics are unchanged.

The existing actual under-layer C++ test now verifies a rejected second
callback, an empty retry (no extra callback), and a subsequent exact
successful batch. Layer constraints and existing invalid/missing rollback
controls remain.

## Actual candidate verification (08:40 CST)

Official Linux binary
`cfbe229ca9f126f5288ff7cd7868d472df326f153fd07b4b7ccc27b21d25364f`,
under-layer unit passed. Original signed N96 project actual normal
route, 168 native frames, 336 physical substeps, 12 original RGBA
captures exact to accepted N96 raw aggregate
`75fb3930aa7bcdc35ebe510a2d782d4b6db587507e40b353675605ec4110d15c`.
All published motion and geometry/cloth/inner/outer/hand/body and
camera traces are exact to N96. No visual changes are claimed.

Signed actual F10 composition is under separate control/toggle
verification; formal registry remains pending. No remote sync or
hardware/artist signoff.

## Signed presentation toggle: a real rejected restore

The first new normal route is exact to N96, but the actual signed
control/toggle visual probe exposed an independent composition defect.
At frame 44 the two are exact, plain frames 60/94 correctly differ, but
first restored authored frame 96 differed even though frame 105 recovered.
All 336 cloth steps and all measured collision/body/support/camera/actor
state remained the same. The actual trace at 45--95 reported
`StreetArtPoseReject,cloth-exposure`: the plain renderer intentionally
clears its physical garment draw cache, but the canonical art-pose
acceptance had incorrectly used that cache as its physics reference.
Frame 96 retained the rejection before the newly submitted cloth sample.

The first candidate is not accepted for the immediate-restore gate.
Added a canonical authored-exposure snapshot owned by the signed
presentation-aligned simulation, independent of the selected draw
cache. The prospective art-pose gate takes the read-only canonical
exposure for this supported single-garment mode; its existing exact
topology, protected body/garment vertices, alpha mask and contact tests
are unchanged. Plain still clears the draw cache. Canonical cloth
publication continues at the authored clock while plain is selected;
a held visual restore reuses that exposure rather than publishing a
new physical sample solely because a visual toggle occurred.
Default non-signed modes retain their existing cache path.

Actual signed replay must be exact to N96 and the control/toggle A/B/A
must restore immediately at frame 96, with stable art acceptance and
all physical traces exact. The previous failed logs are kept.

## Actual canonical-exposure restore passes (08:46 CST)

Official rebuilt Linux runtime
`1ea88aee9ff34d54c52bcccc395dcd25944217047f0548d4671294ff2c243156`.
Existing layer unit (including single-consumption rejected-batch
control) passed; full dependent test target rebuild passed.
Real signed normal 168 frames/336 physics/12 captures remain
byte-exact to N96 (raw aggregate 75fb3930...); every motion,
geometry, garment, camera and pose trace exact.

Signed F10 actual control and toggle each ran 168 native frames.
All sampled physical steps, camera, gait, support and pose clock
are equal. Canonical art-scale decisions are now identical even
through plain mode, and no cloth-exposure rejection remains.
Actual plain frames 60 and 94 differ, while frame 44 before toggling,
first restored authored frame 96, and held frame 105 are exact
RGBA digests. The actual same-frame three-render comparison
also restores exactly (27,742 different plain pixels, replay 1).
Thus the specific prior immediate restore failure is resolved;
this remains a scoped Linux/software-GPU technical check.

Full formal registry and source-hidden package are pending on this
exact binary. No final hardware/artist acceptance.

## Formal N97 final receipt

All 172 registered Linux Release tests verified by unique per-test
JUnit receipts (zero failures/skips) on runtime
1ea88aee9ff34d54c52bcccc395dcd25944217047f0548d4671294ff2c243156.
The independent signed 56-file package was executed with the source
path hidden: the full 168-frame production replay, all 12 selected
RGBA captures and 12 independently rendered binocular pairs are
pixel-exact to N96; physical and art decision traces remain exact.
F10's first restored frame 96 and held frame 105 are pixel exact
against the control, not merely similar. All source verification,
ordinary-path, negative controls and restored publication checks are
separate from visual/art, hardware, and product approval.
