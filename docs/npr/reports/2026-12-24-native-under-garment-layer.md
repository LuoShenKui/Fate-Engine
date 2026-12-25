# Signed layered garment geometry (N96)

## Root cause

Real native diagnostic with distinct signed material-slot colors proved the
dark rectangle on the front vest was skirt geometry, not a shading artifact:
136/136 preselected standing pixels belonged to the skirt, 216 top control
pixels were the top, 306 lower skirt control pixels were the skirt and
105 skin control pixels were skin. The motion, camera, Jolt garment,
support and NPC traces did not vary between original and diagnostic.
Source-hidden package of prior N95 formal baseline remains unchanged.

Original rest mesh has 177 top/skirt triangle intersections in the signed
CPU probe; actual Ozz/Jolt CPU replay had upper/lower contacts on all 168
sampled frames, peak361. Raw Jolt cloth is a lower-resolution physical
cage and signed render mapping. The existing body contact pass does not
impose the relationship between two garments. The intended overlap beneath
a vest requires the skirt to be inside its outer shell, not simply pushed
outward from all surfaces. The Jolt soft-body collision code excludes
inverse-mass-zero pinned particles, so merely adding an outward-facing vest
collision shape is insufficient.

## First native implementation

Signed `garment_contact.under_layer` names the distinct static masked
outer Cloth slot sharing skin and UV0 with the signed inner garment.
Radial constraints use the actual posed pelvis axes and visible signed
outer/body surfaces. They move only the authored upper inner waist plus a
bounded transition below, retain UV/indices/shared seam topology, and do
not touch input, root, 120Hz Jolt physical cage, color, stencil or depth.
The actual final mesh normals update for both simulated and static views.
Every covered upper triangle contact, all body contacts, geometric
orientation and area, and final edge strain are measured. Valid accepted
result requires zero residuals / missing rays / flips / area violations
and max final rest-edge strain < .5; otherwise retain original pose and
report rejection (or fail malformed inputs). This is an actual submitted
mesh constraint, not yet coupled physical cage-to-cage collision.

Initial unsmoothed radial clamp was rejected: maximum static final strain
~.63. Welded neighbor propagation preserves required radial clearance
with bounded gradients; three real CPU static pose samples then had
67/71/69 → 0 covered upper pairs, body0→0, strains
.432953/.234883/.434849, no flips or area failures. The moving approximate
CPU replay has pre-existing 22 body intersections and is rejected.

## First actual native dynamic result and correction

Native signed loader and C++ unit pass. 5mm actual combined profile passed
first20 frames, failed at frame20 due limited smooth transition; 3mm
showed upper65→0/body0→0 on frame20 but final edge strain .694334984
already present after original body contact correction (physical cage
strain .168009 and mapped .193114). The candidate was rejected, not
allowed to proceed with lowered edge threshold. The legacy contact pass
had displaced 150 vertices to remove 204 actual body triangle pairs,
max shift .008993m; local correction at adjacent tiny edges was the
underlying quality defect.

The next revision exposes bounded signed transition and gradient,
preserves the original legacy body correction trace/cache, and smooths
only the final display body-contact displacement field beforehand. Each
welded group retains its original necessary outward displacement halfspace
and signed waist limit; exact final body triangle clearance is rechecked.
The layer then applies independent inward upper constraints and the same
strict total quality checks. Artificial body spike CPU positive control
reduced edge strain .56205→.0440331 while preserving the required outward
shift, fixed body geometry, no intersections, neutral exact and malformed
gradient rejection. New real dynamic check pending.

## Second actual dynamic result; coupled triangle repair

With 10cm signed transition, gradient .30 and conservative smoothed
legacy body-contact displacement, actual combined 5mm candidate cleared
frame20: upper70→0, body0→0, final edge .386604, then failed frame21
on infeasible propagation into a body-gap-limited neighbor. 3mm profile
also cleared frame20 but frame21 exact triangle validation detected
five new body intersections although per-vertex radial clearance was
feasible. Both runs rejected; no acceptance threshold relaxed.

Next correction projects the smooth regularizer onto each neighbor's
actual feasible interval. It may saturate smoothing at the signed body
gap or transition boundary, but final exact triangles and strain remain
hard gates. If the candidate still creates body triangle intersections
between sampled vertices, the existing bounded body contact solver
repairs a local copy; the same upper and body triangle audits plus signed
radial clearance are repeated, and the total final edge/flip/area check
must still pass. If body repair conflicts with upper layer or authored
clearance, the original pose is retained and test rejects. This is
constraint composition, not weakening contact or hiding geometry.

## Third actual dynamic result: an infeasible inner-only fit

Signed 4/8/12 mm reversible outer rest-fit candidates modify only the
exclusive vest POSITION vertices (225 for 12 mm), leaving the original
skin, skirt, UVs and normals intact. Fit 4 first failed at frame 22;
fit 8 failed at 55, and fit 8 with 12 cm transition and 3 mm clearance
failed at 56. Fit 12 with either 3 or 5 mm clearance also failed at 56.
The contact active-set refinement uses the exact legacy intersection
predicate to identify contacted inner triangles and removes only optional
inward smoothing from their vertices. It compiles (runtime SHA d04c17a0)
and the official under-layer unit passed. However, the actual 168-frame
running route still rejects at frame 56: upper 89 -> 0, body 0 -> 40,
repair clears its 14 residual contacts but cannot retain the required
upper clearance, edge strain 0.366281 -> 0.565165. The worst edge is
4.543 mm at rest y=0.9538/0.9535 metres. This is at the authored waist,
not the free hem. Active-set limiting does not resolve mandatory
inner/outer conflict. This candidate is not accepted; do not inflate
the vest or relax the final quality gates by parameter sweeps.

Next design: couple the two actual garment surfaces, with signed bounded
outer-shell compliance rather than forcing the inner shell into the body.
A welded outer displacement field should follow only the overlapping waist
region; preserve free skirt and physical Jolt 120 Hz, re-audit both
body/inner and inner/outer surface intersections, radial clearance,
unchanged non-garment vertices, and edge/triangle quality on both shells.
Require exact rollback on infeasibility. Start with CPU synthetic controls
for neutral, collision, bounded-rejection and unaffected geometry, then
replay the original real route. This is a distinct candidate, not a claim
of physical cloth-to-cloth integration or artistic acceptance.

## Coupled outer-shell compliance candidate (source / CPU only)

Added an opt-in signed `max_outward_metres` (default zero) and
exclusive-vertex validation for the static outer Cloth slot. The solver
uses the actual alpha-tested outer triangle hit by a waist ray, collects
bounded outward requests per welded vertex group and propagates a
Lipschitz regularizer within the waist envelope. Four bounded sweeps
re-query actual triangle positions; the existing inner solver runs on
the candidate copy. Both shells are committed only if the inner solver
passes all original gates and the outer shell has no new exact body
triangle pair (pair identity, not merely count), no changed triangle
flip/area error and changed-edge strain < .5. Body and other slots are
unchanged; the skin/UV/topology and underlying 120 Hz Jolt state are
unchanged. The native shared stream caches adjusted vertices and
recomputes authored-normal deltas for both shells; default-off path
retains existing geometry. New CPU synthetic controls: coupled
collision cleared, unchanged body, bounded outer displacement,
neutral exact, missing-layer and out-of-range rollback all passed.
Real asset candidate is unmodified signed original (not a widened
rest-fit); 3 mm clearance, 12 cm transition, .25 slope and at most
4 cm local outward compliance. This is a test candidate, not accepted
art or a cloth-to-cloth physics system. Official build underway.

First official coupled runtime e651b91f and CTest layer unit pass.
Original unexpanded model frame 0: 61 upper pairs -> 0, inner body
0, outer 32 vertices max 10.49 mm, outer edge .3416, no flip or area
error. Rejected anyway: outer body pair count remained 72 -> 72 but
one new exact pair exists. No relaxation. Second runtime 7e1c0b77
projects new pair faces to zero movement and propagates upper slope
bounds; real frame 0 accepted (30 outer vertices, old exact pairs
preserved), real frames 0–15 accepted, frame 16 fails with two upper
triangle contacts despite negligible inner ray displacement. No body
contacts or strain/area issue on rejected frame. This exposes triangle
interior crossing, not a worn-out clothing parameter. Added exact
upper/inner pair-driven seeds for outer touched faces, alongside radial
sampling, bounded by the same signed compliance and exact collision
active-set gates. Official rebuild and real replay in progress.

Third official runtime 6d0a55a3 passed unit and actual frames 0–21.
Frame 16 inner/outer contact now zero. Frame 22 rejected: upper
106→0, inner body zero, no flip/area error; outer body 80→72 with
no new exact pairs, but outer edge strain .501874 fails strict .5.
Added posed-edge projection: when a modified edge would exceed the
quality target .485 and the original edge is feasible, bisection
reduces the endpoint radial displacement to the largest feasible
common scale. Actual body-pair active set is re-run after edge
projection. Unchanged final .5, exact body-pair subset and both
layer/triangle gates. Rebuilt d6107f48, official unit passed. Actual
native route replay underway. This is not acceptance yet.

Fourth actual d6107f48 confirmed the original vest itself has a
pre-strained edge: 5496/5501 at y .9856/.9650, rest length 20.81 mm,
original .53789 strain, outward candidate .50187. Pure radial
projection cannot repair an originally infeasible edge. Fifth
runtime 316705d6 includes bounded local tangential relaxation
(max 5 mm, same total signed displacement bound) preserving radial
component, exact body/upper/shape audits. Frame 22 accepted at .485032
with no other regression. Frame 23 exposed a second original vest
edge 5225/5223 at y 1.0398/1.0578 with unchanged original .585671
strain. Thus the imported vest's skin weighting itself is defective,
not just cloth overlap. Avoid blindly broadening the runtime solver.

Reversible model conditioning candidate uses original signed CC0
asset, exclusive top vertices only, pure torso (hips/spine/chest/
upper-chest) influences, welded bind topology and eight local
weighted smoothing passes inside the waist-height envelope. Exactly
238 top vertex weight/joint records changed; all positions, UV, normals,
skin outside the vest, skirt and body/face are byte-exact. Actual skin
joint lists agreed across imported skins. The two diagnosed edges'
skin influence L1 jumps reduce 1.480→.277 and .920→.260. All modified
weights sum to one within 1.2e-7. Derived SHA 696abfb6b07f120a87aa3ae7321fffc9a4b5acf6ff52f5d08ed53a2c355a9208.
Existing signed original unchanged. Real unchanged binary is replaying
this independently authored candidate; no artist or product signature.

Vest conditioning and existing runtime 316705d6 accepted actual
frames 0–55, including formerly failing frame 23. Outer edge strain
at frame 55 .25189, no new body pairs and both inner contact counts
zero. Frame 56 now has exact upper 91→0/body0 but short inner waist
edge .564022, unchanged original hard .5 gate rejects. This is
distinct from the earlier inner solver's body penetration: the coupled
solver has eliminated both contact conflicts but the small seam
edge still deforms too far. Added bounded ≤3 mm tangential inner
relaxation only for coupled mode, projected orthogonal to radial
direction, within original signed transition/total displacement,
only if full upper/body/radial audit remains clear and final
quality <.5. It does not mutate Jolt, alter free hem, or relax gate.
Official rebuild and actual repeat in progress.

## Physical collision reference and render-cage envelope diagnosis

Final inner tangent runtime 334d4287 accepted frames 0–59; at
frame56 .564022→.485119, 57 .633942→.485158, 58 .666137→.485186,
59 .656387→.485209, exact contact and radial clearance remained
clear. At frame60 the *pre-layer* legacy body solver had 196 exact
triangle pairs, moved 128 vertices by up to 41.35mm, and created
1.48395 edge strain despite Jolt cage .17619 and mapped raw .19633.
Body smoothing candidate .546904 still had eight actual pairs and
was rejected. This is a different root cause: physical collision
reference/proxy versus actual high-resolution body/cloth geometry.
No material concealment or tolerance change.

Rest geometry measurement of the 168-particle signed patch cage:
inward mapped-render radius residual p95 18.43mm, max 42.34mm
(pinned waist); free hem and lower rings max ~14.8mm, affected
7.832mm waist edge 6505/6502 has 8.57mm vs .83mm inward residual
on its two actual mapped vertices. Existing uniform physical
vertex radius 6mm is smaller than the measured free residual.
Added signed opt-in `jolt_vertex_radius_metres` with same Jolt
validated [.001,.04] range, default .006 unchanged; .021 candidate
represents ~14.8mm free inward detail + 6mm nominal margin. Signed
negative profiles reject out-of-range/type/non-physical cloth.
This changes actual physics (not the render correction or 120Hz
cadence), so verify noncloth camera/actor/pose exact and physical
step counts, pin/cage/mapped strain rather than claiming cloth bytes
identical. Official build running.

A separate pipeline mismatch is visible in the source: cloth
advances on raw animation before final support/swing articulation,
while exact rendered contact uses final published body. Frame60 right
swing applied -13.6865 degrees and left +1.1830; support soles not
active. Prepared an isolated deferred-tick candidate: queue the same
physical timesteps, execute once with final presented body pose before
garment/display submission, report exact animated vs presented
thigh delta. This must be tested separately from radius, then promoted
to a signed production configuration only if actual quality passes.

Official runtime 7e26fd0a signed physical radius validation:
under-layer unit passed; valid 21mm profile passed;
signed .041m, string "21mm" and non-physical cloth rejected. Actual
21mm radius-only route failed, despite body contacts improving.
Frame0 outer contact demand increases to 177 (old 61), frame21
cage strain .545078 fails .5, frame22 .593642, frame23 cage .638719,
mapped .540120, final .574174, two triangle flips. Therefore reject
the uniform 21mm margin for this asset; default 6mm remains unchanged.
This evidence confirms the need to correct body-pose composition /
collision mapping, not globally inflate the collider.

Applied the deferred presentation-physics candidate in the original
runtime only behind a smoke diagnostic flag. Same signed conditioned
vest, original 6mm radius, same physical ticks, no extra time.
Candidate queues the existing tick and actor transform and executes
against final supported/swing/art pose immediately before garment
commit; reports thigh translation/basis mismatch. It preserves the
original default when flag absent, and must pass the original real
route and all quality gates before becoming signed production behavior.

## Actual presentation-aligned collision candidate passes

Prototype SHA 73c504b70044d089fe1db9953dea09bafd4e8b1831c4749b23f122d5af7a5c47,
original 6mm radius, signed conditioned vest. Actual 168/168
native frames and 12 raw RGBA captures passed the exact experiment
gates: 336 physics steps, same noncloth/camera/pose/support/animation
and NPC trace as N95, peak cage .368132, mapped .281625, final inner
.445738, outer .402064, inner/body residual zero and no upper pair,
no triangle flip/area error, no new outer/body pair. Frame60 actual
thigh translation difference .086872m, basis difference .228111;
correction 41.35mm -> 8.999mm, final strain 1.48395 -> .322492.
The original root cause is now evidenced, not inferred. Real
red/green/blue material slot rerun 168 frames/12 captures with exact
physical and noncloth traces: old waist ROI 136/136 green skirt,
new 136/136 red vest, blue/unclassified zero. Same standing camera
natural-color screenshot visually removes the dark crossing; user
sent this image with explicit technical-candidate status. No
final artistic/product/hardware acceptance.

Promoted prototype flag to signed `jolt_follow_presented_pose`
boolean, opt-in physical cloth, currently restricted to existing
player locomotion with supported foot/art composition. Other actor
paths reject the option instead of silently ignoring it. Default
false preserves the original physical path. Production profile
uses original 6mm radius; signed malformed/wrong-type/no-cloth
negatives, actual exact prototype equivalence, all regression and
independent package remain to be executed. Prototype env flag
removed. Build of signed production path underway.

## Signed production replay and standalone closure

Official Linux runtime cca06213ce133fc70b4a6647331f8ddc07f97af1f9ecb5b75dc24fa5446e2342
compiled without the experimental environment toggle. Signed true
profile replays all 168 frames and 12 captures byte-exact to the
prototype, including 168 collision-pose, cloth, inner/outer,
body-contact rows, 25,704 secondary bone matrices, and all 12
capture hashes. Signed wrong-type, physical cloth disabled and
unsupported player no-foot-support controls rejected at load with
the intended specific errors. Original N95 profile omitting the
option independently replays all 168 frames and 12 captures
exactly (raw SHA 45c381508f4837e3177a260b1743390fd4fb2d86cca275febeec686b7f9adf2e).
Selected raw SHA 75fb3930aa7bcdc35ebe510a2d782d4b6db587507e40b353675605ec4110d15c.

The original staging tool verified 56 independent, hash-bound files.
Moved the entire source project away; standalone runtime replayed
same 168 frames, all dynamic/art/cloth traces, 12 main RGBA exactly;
12 stereo pairs / 24 independent raw frame hashes verified (stereo
aggregate SHA 2a86096639f42b4790e4a0472fce072560225b65e9e9b86f6a548d213c688a2b).
Verified package SHA 97f77c07b4e643b7a1a7e924d53dcb62278d86856272cd3a12edbaa95b11e8bf.
Linux software Vulkan, not physical device or final art signoff.

Added reproducible in-repository authoring command for CC0 signed
vest torso conditioning, with explicit slot/bone/envelope arguments
and immutable original descriptor/source. Tool replay produced the
selected derived SHA exactly. Also added a native trace acceptance
CLI to validate measured frame/cloth/inner/outer/hand/pose gates
and exact noncloth state for the signed and independent routes:

    python native/tools/author_vest_weights.py --project ORIGINAL.project.json \
      --output-project CONDITIONED.project.json --slot F00_001_01_Tops_01_CLOTH
    python native/tools/verify_presented_cloth_trace.py --baseline BASE.log \
      --candidate CANDIDATE.log --receipt ACCEPTANCE.json

Formal full build completed. Per-test registry initially passed 85
before editor export test 86 encountered actual tmpfs capacity
ENOSPC, not a logic assertion; staged duplicate package was already
uploaded and removed after verifying its hash. Retesting against
same binary with space restored. No failure discarded or counted.

## Formal N96 final receipt

All 172 registered Linux Release tests passed with unique per-test
JUnit receipts and zero failed/skipped on exact signed-production
runtime cca06213ce133fc70b4a6647331f8ddc07f97af1f9ecb5b75dc24fa5446e2342.
The first 86th editor-export attempt encountered explicit temporary
filesystem ENOSPC; that rejected log/XML is preserved, the staged
duplicate was archived and removed, and the exact test passed on
re-execution with the same binary. The 172 count contains only
successful receipts. Independent runtime/package, default legacy,
signed negative controls, and 12 true binocular pairs remain as
reported above. No remote synchronization, hardware nor final artist
acceptance. The separately identified failed deferred-tick consumption
edge will be addressed in the next local change, not hidden in this
successful normal-route receipt.
