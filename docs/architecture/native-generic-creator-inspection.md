# Reviewed generic rig: first Fate Creator inspection mode

Source audit: 4ce80dc. The prior signed review-only generic-rig-creator-preview
profile was actually validated at aae5631 (nine selected CPU tests; 10 consumed
dependencies, 18 stable bones, seven groups and 36 refusals). See the existing
native-generic-creator-v2-semantic-sidecar architecture and the b7f29cb actual
evidence. This document proposes two independent future acceptance stages.
It is not a claim that either stage is implemented or that Creator can edit or
admit a nonhuman product today.

## A. Typed source owner and bounded pose witness (CPU first)

The existing private DecodeReviewedV2 in native_project.cpp reads the exact
reviewed Project SHA, schema, normal decoder and V2Closure, then verifies the
generic wrapper, exact DCC plan bytes and actual asset semantics before
Complete(). ReviewedGenericReceipt currently returns JSON; that JSON is
evidence, not an editor authority. Add an explicit review-only factory
OpenReviewedGenericCreatorV2(path, reviewed_sha256, error), using the same
decoder, rejecting every other profile before loading/allocating the owner.
Do not reopen the files or construct a Project from receipt JSON.

A small native_verified_generic_creator.h defines
NativeVerifiedGenericCreator: private constructor/factory friendship,
non-default/noncopyable, immutable storage, shared_ptr<const owner> return.
Move only the actual shared_ptr<const SkinnedCharacter>, verified
NativeGenericRigSemantics and provenance from ReviewedV2Decode, not the world
or NativeProject. Public access is const references/spans to the inspected
asset, semantic inventory, strong source revision and complete consumed
dependency map, and the bounded pose witness. Never expose a mutable Project,
scene placement/recipe, editable clip or writable asset. No method for
runtime admission, retargeting, branch scaling, physics, save or packaging.
The existing verified physical owner rejects this profile.

Refactor V2PrecisionReceipt (native_project_v2_audit_detail.inc) so a private
typed witness includes actual AuthoredPrecision NativeCharacterMotion
samples at normalized 0, .25, .5, .75, 1 and actual finite skin positions
using SkinPosition on the exact decoded stream/palette. All existing precision
decoder/guard/receipt checks remain, including 4096 point cap, node count,
sampler mode, source identity and actual digest/closure. Old three profile
receipt shapes/values/pose_skin digest remain unchanged, including old
generic audit creator_admitted=false, branch_scale_editing=false and
render_executed=false. Generate JSON from the typed witness in the same
order and precision; compare existing exact sample receipt and digest
before/after. Owner factory and audit share this calculation, not two
independent implementations. Add Bind as a separate owner-only pose from the
actual decoded bind_world, with independent finite SkinPosition skin data;
do not let it alter prior receipt JSON. Owner can expose the exact five
audited arrays and the bind pose, not a live motion engine. First UI audition
is intentionally discrete, no interpolation, foot IK or arbitrary time.
A later separately validated continuous sampler may use the exact retained
clip; don't represent five samples as a continuous 60fps or 12fps playback.

Use actual skin positions over bind and all five keys for one invariant
inspection bound: finite AABB center and enclosing sphere (all points, not
only joints, no guessed human proportions). AABB midpoint in double; radius
max distance to midpoint, reject nonfinite/zero/overflow, use safe conversion.
Keep exact model-space positions; render stage at identity placement, never
silently resize the asset. SceneRenderer::ViewMatrices currently uses 55 degree
vertical perspective FOV, near=.05, far=120. Compute the smaller of vertical
half-FOV and atan(tan(vertical-half)*aspect); fit sphere at padded distance
r/sin(min-half), also ensure d-r>.05 and d+r<120; explicitly refuse
unfittable viewport/aspect/radius rather than silently clip or scale.
Use one tested helper for Fit/Zoom/Orbit distance limits; clamp pitch away
from the up-vector poles and reject non-finite inputs. Fit remains across
pose choices and viewport resize, while user zoom is explicitly framed
inspection. Display actual bounds/dimensions and named axis views (+Z,
45 degrees, +X, -Z), not a guessed face or anatomy-specific camera. No
head anchor or fixed 0.85/2.25m presets.

New optional component test uses existing actual
native_project_v2_generic_creator_fixture.py generated 10-dependency input
with the exact committed GLB f503a599..., DCC plan 18d3d78f..., constrained and
baked WingA motion c1d0b98f... and prior actual 9-witness sequence. Factor
only fixture creation/reusable verifier code out of that existing test;
keep all original assertions/refusals and names. Assert private constructor,
const-only access, distinct owner instance on cold/reopen and relocation,
exact provenance (outer, manifest, GLB, material, motion, wrapper, plan,
Recipe/scene and complete 10-file closure). Compare all 5 keys, all 20
node matrices, all 54 weighted positions to existing strict independent
GLB FK/LBS and DCC numeric witnesses at original .0003; assert protected
nodes/vertices exact, genuine WingA movement and return. Prove binding
neutral shape defaults remain 0, not edit controls. Independently measure
owner bounds against every actual sampled and bind skinned vertex and
verify actual projected point frustum at several aspect/angle extremes
including rejected unfittable giant/nonfinite/out-of-clip inputs.
Retain owner after source mutation; fresh open with stale reviewed SHA or
tampered contained byte refuses; retained pointers/matrices/labels/hash
unchanged. Exact separately reviewed rehashed opaque label may reopen as a
distinct owner; malformed sidecar/wrong profile fails, including dry and
physical profile routing. Full original and relocated inventory unchanged.
Ordinary v1 runtime, ForEdit, WithFileAccess and stage remain refusing v2;
old precision and semantic CPU suites rerun. No graphics for this stage.

CMake: existing default OFF FATE_NATIVE_BUILD_PROJECT_V2_AUDIT controls
compile definitions only on native_project.cpp and private semantic static
library; owner code under that existing opt-in. Optional owner test/fixture
invocation registered in native/cmake/project_v2_audit.cmake; actual
OFF-ON-OFF configure scope test updated. No shipping linkage/ABI under OFF,
and ON does not change any product admission. Explicit audit-enabled builds
already carry inspection symbols; do not claim they have shipping symbols
absent, only the default OFF shipping graph. No mutable runtime/renderer
API change.

## B. Native editor inspection (only after A is GREEN)

Current native Creator requires nonempty CharacterIdentityControls (original
FATE_ID shape family); RebuildCharacterCreatorPreview demands a unique
signed FaceField head and fixed head/full-body distances. Do not relax or
route arbitrary rigs through those gates. EditorWorkspace::Draw already
has an early-return fullscreen Creator path. Add a separate mutually
exclusive read-only mode with the same Fate Creator design and the real
scene preview renderer, optional default OFF
FATE_NATIVE_BUILD_GENERIC_CREATOR_INSPECTION (requires audit ON, native
editor target). No changes to native_editor.cpp ordinary RunNativeEditor /
NativeEditSession::Open / project save/export APIs. Use editor_imgui.cmake
for editor-only linkage and define; avoid conditional layout differences
across TUs (unconditional opaque shared_ptr state member and out-of-line
helper or one consistently propagated editor-only definition). No new
dependence on this editor code from room/player, no shader/renderer rewrite.

Add View > Inspect Reviewed Generic Rig... and corresponding small/start
screen toolbar button; use existing text input/modal pattern. Require
explicit path to the v2 descriptor and separately provided expected 64-hex
review digest; never auto-populate trust from files. Show source gate
failure inline, leave previous ordinary workspace untouched. Block when
dirty, dragging, exporting, existing Creator or live unsigned motion
audition would conflict; no implicit discarding or switching Project.
Owner loading is synchronous and bounded initially, use clear status.
On success open read-only fullscreen panel with a retained owner and
independent SceneRenderer. Existing preview uses
Initialize(SceneGeometry{},false,true), SetCharacter(asset,{0,0,0},false),
SetCharacterPose(actual pose), SetCamera and SubmitViewport. Reuse these
legacy single-character preview methods, not owned trio API. Retain owned
stage geometry and asset before renderer; release renderer before owner to
honor borrowed storage. Do not apply a fake project Fidelity: explicit
technical generic inspection lighting/1x, no shadows/physics/world.
No Creature skin editor, facial assumptions, sliders, or "signed playable"
badge. Do not alter shader settings on the ordinary scene.

Important rendering lifetime: fixed bgfx view slots are global, shared by
normal workspace and scene preview. Clicking modal Load queues mode
transition for next Draw; no generic submit in the same frame as previous
scene. While active, return early before the ordinary toolbar/viewport/
simulation/keyboard shortcuts. Submit only one preview per Draw using
separate SceneViewportTarget; close returns to ordinary Draw next frame,
restore old camera and selection without rebuilding/saving. Ensure
CanPlay/PlayRequested cannot transition while active, no export/save/undo
or edits of the held asset (even shortcut). Disallow concurrent owned-trio
mode; check active renderer guard. A rejected owner/renderer/action must
not leave an active generic mode/label or display an unrelated old pose.
For pose select call SetCharacterPose with owner array; only update UI
selected key after success, no renegotiating source or scene pose. If the
GPU pose setter can partially mutate on failure, fail closed by destroying
the inspection renderer/preview on failure rather than assuming rollback.
Handle allocation/invalid viewport gracefully and explicitly label invalid
frame, never use an unrelated texture as successful output. Reuse existing
ImGui texture color path/origin flip, hiDPI size caps and right-drag/wheel
orbit; fit from exact bounds and current aspect. Show Bind and 5 exact
reviewed key buttons/time label, static hierarchy of stable bone IDs and
actual parent, group kind/root/members/protected complement including mesh
and rig non-bones, motion track IDs, neutral target names/defaults read
only, source revision/closure count and copyable full digest. No implied
morph animation. Separate clearly from normal humanoid Creator. Close/
window quit not saving or auto-adding the reviewed asset; no new Project
preference persistence.

Actual test: native/tests/native_generic_creator_inspection_ui_test.cpp
with real SDL input QueueEditorInput, ImGui DebugLocateItem geometry as
existing asset inspection UI test, actual Vulkan offscreen bgfx and
EditorImguiRenderer compositing. Invoke through Python same validated
fixture builder used in A, on an ordinary repo navigation v1 project
(or start screen as separate case). Wrong SHA and rehashed foreign plan
refuse with no mode and prior viewport; actual modal path+digest typing,
successful open, exact visible group/root/bone/shape/read-only text,
click Bind and WingA .5 then 1, +Z/45/+X/-Z and fit, actual mouse orbit
and wheel, no controls for mutations, no normal play/shortcut actions.
Use read-only inspection diagnostic accessors (no test mutation shortcut)
to compare SnapshotCharacterPublishedPose with separate CPU owner witness
and observe scene renderer camera/texture dimensions. Independently read
texture via existing bgfx blit/readback pattern (editor_image_test.cpp):
nonbackground visible silhouette in actual stage and correct panel texture
presentation, camera views differ, bind vs moved pixel changes, loop
and identical camera/state repeat within backend exactness; measure
foreground bbox not clipped at Fit at 2 aspects and actual projected
vertex frustum. Avoid claiming artist quality from technical marker geometry.
Wrong/changed dependency after retained open cannot mutate visible source;
close, fresh refusal then exact independently relocated reopening. Return
to ordinary session and verify geometry revision/selection/camera/pose
and source inventory unchanged; repeat close/start screen. Select existing
ordinary workspace, asset-inspector/motion audition and humanoid Creator
regression tests on exact valid fixtures. CTest separate optional SDL test,
only when option and Vulkan offscreen both ON; no shared source/asset writes.
Require actual compiled CPU A green before starting B, then actual GPU+
SDL key interaction and receipt before calling this usable read-only
Creator inspection. Full production Creator admission, arbitrary editing,
control rig, retargeting, physics, fully signed scene and final visual art
remain explicitly separate.
