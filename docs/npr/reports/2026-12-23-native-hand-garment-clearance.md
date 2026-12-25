# Native hand/garment surface clearance and transition authoring

Requirements R03/R04/R06, acceptance V08-N07. Existing lower-body cloth
contact proxy does not include bind-pose hand and forearm triangles. A zero
lower-body residual cannot establish full hand/skirt clearance. This report
separates authored pose, actual renderer geometry, validation and art.

## Actual diagnostic and selection

- The narrower inward 6° idle variant appeared to relax the arms in wide
  views; middle views showed fingers partly hidden by the skirt. Isolated
  diagnostic gathered 2748 real upper skin-source hand/forearm triangles
  using the explicit lower-arm roots, matching body texture alpha and final
  submitted cloth mesh. Original idle 71/84 published exposures had surface
  intersections (peak174); inward6 worse 78/84, peak227. Rejected candidate.
- A smallest tested 3° outward upper-arm idle revision zeroed 84/84 sampled
  exposures. Original final native static read-only diagnostic inspected all
  168 display frames (142 positive, peak174); strict mode rejected after
  completing all frames. Signed idle3 all 168 zero, 12 true raw SHA matching
  the previous native renderer. All camera/foot/support/cloth data identical.
- Actual running transition audit uncovered further intersections: original
  run 51 geometry updates positive at peak224; idle3 alone peak229, so not
  sufficient. Upper-arm outward 4/8/12 degrees still failed (29/21/10 updates,
  peaks230/136/50). The chosen approach preserves upper-arm swing shape with
  8° outward and converts a world-Z forearm clearance adjustment per local
  ancestor key. Forearm8 still four stop frames, peak38. Forearm12 made
  ordinary run, start and stop clear, but sprint stop had two residual frames
  (156/157, peak6). Forearm14 selected as minimal tested variant clearing
  the separate sprint stop without changing the action clip itself.

## Permanent read-only audit and reproducible authoring

`4177a55`: original signed body slot is retained in loaded contract. The
optional native `MeasureGarmentSurfaceContacts` uses the original mask and
triangle surface predicate but never resolves/mutates geometry. The generic
renderer limb audit accepts explicit rig roots and measures final submitted
positions; headless fixture explicitly selects two lower-arm roots and logs
each actual display frame. `measure` retains evidence; `clear` rejects any
positive intersection in a complete declared non-contact sequence. No probe
cost in normal rendering. Pure CPU positive/alpha-cutout/separated/shared
index/bad mask cases, focused 3/3 and exact commit full Linux Release **152/152**
(0 failures/skips, 76 graphics, 6 review, 430.91 seconds). This measures
triangle surfaces, not closed-volume containment or all hand-vs-torso issues.

`bbee7de`: `native/tools/author_shino_arm_clearance.py` reproduces the exact
signed chosen raw idle/move clip bytes on a separate source clone; source
asset/clip/other tracks retained, signed native preflight passes, repeat
refuses overwriting. Only two upper arms on idle, and upper/lower arms on move
are altered. Core Requirements/Acceptance V08-N07 records the new gate.

## Actual combined candidate evidence

Independently relocated native package from the original project with source
path moved away: ordinary run/start/stop, sprint-wide and sprint eye-level,
168 display frames each, 12 raw capture SHA per condition, all 504 frames
strict hand/forearm-to-skirt intersection count zero. Foot/support/physics/
cloth records match earlier selected 30Hz route. Sprint actual visible smear
511 pixels; eye-level 12 cropped and 3 verified depth-occluded; actual depth
restoration exact. Full ordinary-run camera/physics/arm audit replay 168 raw
960x540 SHA all verified, compared real-time and half-speed. These are
runtime technical gates, not artist or device acceptance.

## Separate jumping gap

A later actual `idle_air` 360-frame probe exercised idle/jump/landing. Hand
contact was zero throughout, but lower-body skirt residual was 48 pictures,
peak11, despite 720 physical steps and cage/mapped strain .401/.379. The
first audit correctly retained complete evidence but its scenario-frame
counter initially required fixed168 rather than actual360; source was
corrected to consume declared `preview_frame_count`. Isolated repeat
with corrected audit passed hand clearance all 360 and reproduced the
lower-body residual exactly. Diagnostic stalls concentrated in original
waist seam fixed/near-fixed vertices y1.04184–1.07628 (515/767 sampled stalled
vertex rows exactly pinned). Do not claim jump cloth acceptance. A signed
8mm waist-fit candidate and, if necessary, 12mm candidate are actual
follow-up tests; ordinary and sprint hand clearance must also be repeated
if selecting wider waist geometry. No collision threshold relaxed.

## V08-N08: animated authored waist reference

The 8 mm signed geometry enlargement still produced 32 failing frames
(peak 6 contacts), while 12 mm could clear the probe at the cost of a more
visible geometry change. Neither is required: the existing 4 mm asset
has 109 authored upper-seam vertices weighted to hips, spine and chest.
A rigid pelvis-only pin reference does not follow the same skin. The
opt-in `jolt_waist_follow_nodes` list explicitly declares those bones.
At initialization the cloth implementation builds a static weighted
mapping from the original waist vertices to the pinned cage particles.
On each real Ozz pose it adds the authored skin displacement relative to
the rigid pelvis reference. Lower cage particles, Jolt pin constraints,
material, mapped mesh, collision gates and the original asset are
otherwise unchanged.

The isolated and production native paths matched on jump (360 frames),
ordinary run (168), and sprint (168). All recorded lower-body residual and
hand/forearm intersections were zero. The jump ran 720 internal steps and
180 presentation publications, cage/mapped strain approximately .422/.456,
pin error under 0.002 m; ordinary and sprint retain the same thresholds.
No artificial hem fallback, pose/camera/physics substitution or collision
threshold relaxation was used. The opt-in field is empty by default.
Unknown/duplicate/missing pelvic or spring-chain nodes and unsupported
source skin influences fail the actual Jolt initialization preflight.

Actual original SDL/X11 editor: opened the garment panel, suggested and
displayed Hips/Spine/Chest, enabled the guide, saved, cold reopened, played
the real scene, stopped, then disabled and restored the original 49
project/dependency files byte-for-byte. The enabled GUI-saved descriptor
SHA256 was af51fbbca0599d81601b986e544f1aef44c7ed63b4176ef100c5b6625513ee39.
A separate independently staged 49-file package was executed with the
authoring source path hidden. All three modes matched the production raw
12-frame SHA capture sets and motion/physics/camera/cloth traces exactly.
Cloud software Vulkan/X11 evidence is not physical-device or artistic
acceptance. The next separate issue is the visual takeoff/air/landing
motion: the original Air clip loops continuously, which is unsuitable for
an action that should begin at an authored takeoff key.

Release CTest: 152/152 passed, 76 graphics and 6 review, 0 failure/skips.
