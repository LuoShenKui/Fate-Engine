# Routed actor signed surface support

## Scope and contract

An additional routed scene actor may opt into the existing two-leg
presentation support system using `additional_actors[].support_sole_material`
and authored `character.locomotion.walk_support`, calibrated stride
(`walk_cycle_meters`) and a fixed nonzero `presentation_pose_hz`.
The material must resolve unambiguously to the signed rig's shoe surface;
four fixed heel/toe vertices are identified on the original skinned mesh.
A missing, ambiguous or incompatible material is rejected. Secondary
springs, Jolt garments, per-state exposure, or swing composition with this
new routed support configuration are explicitly rejected until that
combined solver has its own acceptance evidence.

The autonomous root motion, navigation, collision, pose publication and
ordinary authored animation remain independent. The optional correction
on each display frame operates on the exposed pose, with an unchanging
24 Hz authored exposure in the initial acceptance scenario. A discontinuity
or ineligible phase clears the support anchor. The ordinary presentation
debug bypass uses the uncorrected pose. Existing actors without the
selector and walk support retain the original path. Existing player
support calls do not pass the new surface feedback.

The surface feedback is a local per-call input, not global state. It measures
the actual skinned toe position instead of assuming that a bind-pose
ankle-local offset stays exact after articulation, and stores the actual
published contact for the next display frame. The original two-bone
solve preserves segment lengths. A rejected candidate may retry a
bounded 0.25 mm step vertical lift, at most 3 mm, without changing the
root, ankle orientation, or horizontal request. The four signed vertices
must remain within the original presented heights (no more than 0.5 mm
down and 3 mm up). These are sampled surface limits, not a certification
of full shoe collision or a physical cloth solver.

## Acceptance

1. Signed descriptor parsing, rejection of absent/incompatible selectors,
   route save, cold reload and restoration without altering signed assets.
2. Legacy solver behavior and candidate micro-lift, bounded leg lengths,
   and unrelated matrix equality.
3. Three actual mixed-rig route recordings, 168 frames each, replayed
   with original Ozz motion hashes exactly matched before candidate
   evaluation. The same strict gate is used across old and new trials:
   original continuous motion unchanged, fixed exposure and sample count,
   planted near-ground core P95 ≤ 2.1 mm/frame in both feet when sufficient
   samples exist, global near-ground held P95 improved against the original
   route, bounded vertical displacement, and head-on stop safety.
4. Native rendering of the same three routes and an opt-out control:
   signed correction matrices match independently compiled replay, original
   navigation and primary actor physical/presentation streams remain exact,
   actual capture review, package dependency closure and source-hidden
   replay. CPU preflight is not final visual or product acceptance.

The chosen preflight: 1.4 m stride; 0.06 m correction; phase windows
left 0.02–0.48 and right 0.52–0.98, 0.02 fade; planted 0.06 m/s and
edge 0.24 m/s. Near/far core P95 approximately 1 mm/frame, far held
P95 14.41 mm vs 30 mm original; maximum downward marker delta 0.499 mm.
The preceding alternatives were rejected without changing these gates.

### Native candidate validation

The new Release binary rejected five malformed signed-support projects.
The registered support-skin and route-authoring checks passed, including a
routed support descriptor saved, reopened cold, and restored with every
unrelated signed field unchanged. The option-absent long route matched
all original physical streams and all twelve RGBA captures exactly.

The same binary rendered all 168 frames each of near, head-on stop, and
far routes. Every one of the 504 corrected matrix hashes matched the
independent CPU replay. All original primary pose, physics, cloth, camera,
NPC world movement and NPC exposure streams matched; the correction
changed 37, 13 and 127 NPC presentation frames respectively. A fourth
168-frame composition enabled the existing soft peer camera and selected
uniform palette; its original dynamics and all corrected CPU matrices
were also exact, with twelve new real rendered captures. The combined
RGBA SHA-256 is
`9bb8886357ef2bb7efc2aed309cbcb6baf0850c3d4514a64af37a8226fad5eeb`.

These captures are technical native rendering evidence. The inspected
contact sheets do not constitute final human animation/art acceptance;
close camera crop and ordinary scene appearance remain review questions.
The full registered regression and independent package are separate gates.

### Formal integration and package closure

All 168 registered native regression cases passed against the same Release
executable. An interrupted cloud command was resumed using 95 existing
per-test JUnit receipts; remaining 73 tests ran against the exact same
executable. The initial standalone export then exposed a dependency
closure schema omission: Python staging rejected the new signed selector.
The staging descriptor validator was repaired to admit the selector only
with authored routed walk support and stride. It remains a material
identifier, not a path, and the native bundle validator resolves the
actual signed mesh. The new offline closure test validates the exact
staged descriptor and rejects missing/orphan/invalid selectors.

The repaired 56-file signed package was relocated with the source project
hidden. All 168 frames, original dynamics and corrected support matrices,
and all twelve actual RGBA captures reproduced the combined candidate
exactly. The original executable SHA was preserved; the affected staging
and relocation tests are verified separately after the script repair.

### Native Inspector authoring

Select an actor with a committed routed signed support profile in the
native Scene Inspector. The "Signed routed foot support" section exposes
the calibrated stride in meters and each foot's phase begin/end/fade,
maximum correction in meters, planted slip and edge slip in meters per
second. The signed sole material, chain identities and contact geometry
are displayed/retained, not replaced by the control. A local draft can be
reverted before applying. Applying validates and prepares the original
native scene before publishing the project descriptor; pending Recipe
changes, unsaved placement/route edits and unchanged drafts cannot be
applied. A failed preflight leaves the saved descriptor intact. Reopening
and Play use the saved parameters, while the primary actor remains
unchanged. See [N81 actual authoring report](../npr/reports/2026-12-24-native-routed-support-inspector.md).
