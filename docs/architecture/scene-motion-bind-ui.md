# Scene Motion — ordinary Editor UI source slice

The existing verified core [Scene Motion Stage/Bind](scene-motion-bind.md)
is not itself a graphical authoring workflow. This additive UI uses its same
opaque Stage receipt and reviewed consumed-dependency transaction, not a new
animation format, loader, renderer, timeline or automatic retargeter.

For a supported ordinary saved primary stationary scene actor, even before
any clip is bound, open **Actor → Scene Motion…** (or the compact Scene Motion
button). Use the existing motion GLB Browse/Read Clips and indexed selection,
same-rig rotation-only importer. **Stage Scene Clip** writes only the immutable
digest-named JSON asset; the modal displays Stage path and SHA. **Validate
and Bind Scene Clip** explicitly invokes the same core transaction with the
ordinary completed-host-frame native sampler at phase zero, actual selected
Fidelity, distinct viewport target submission and real readback, before
descriptor CAS. It adopts that exact accepted target and Project owner,
without rebuilding or clearing unrelated forms; the modal shows the native
accepted frame and explicit Close. No bgfx frame advance from ImGui Draw.
Cancel abandons only the Stage receipt; the unbound immutable asset remains.
Changing file, rereading the catalog, changing selected clip or adopting a new
Project invalidates the receipt. No binding by file path/hash text alone.

The existing core readiness conditions are shared as a cheap session-only
blocker (no file rehash per Editor frame); actual Stage/Bind still perform
their exact ordinary v1 and consumed dependency rechecks. Saved/local
complete seal, no unsaved changes, no clean retained Undo/Redo history, no
unsaved Fidelity/presentation overrides, and supported role constraints
remain unchanged. The modal does not permit motion playback/unsigned audition,
drag/camera grab, export, other busy Editor work, Play or window-close
while open; it owns input before the ordinary shortcuts. Initial binding
requires supported ordinary 1x viewport, no active or paused motion/spring
solver, no unsaved cadence or clip-specific drafts, and no separate saved
environment/primary-character revision history (explicitly resolve/reopen,
never discard it silently). Unrelated value-only placement/Inspector forms,
selection, camera/dock and presentation stay in the same workspace.
Saved hitstop or
smear keeps the explicit Bind action disabled and explains clearing existing
marker controls and cold reopen/restage. Stage itself may still write an
unbound digest asset with markers present. No automatic cue clearing or
retime, no independent animation-simulation event and no loss of marker
data on cancellation.

## Planned bounded actual UI acceptance

Separate Linux software Vulkan CTest
`fate_native_vulkan_scene_motion_bind_ui` builds the existing CPU fixture
with the same owned canonical temp root, bounded complete inventory SHA,
fixed generated private source/clip paths, confining native preflight,
actual unanimated scene actor binding API and independent cold Open.
The Python fixture's original CPU mode remains unchanged. The UI branch
also runs the actual coherently repinned invalid absolute Recipe refusal
before mutable open; no arbitrary user scene input.

- Exact repository technical same-rig fixture (existing Root/Child and
  existing two actual rotation clips), initial scene viewport nonuniform,
  no actor motion yet. Actual SDL Actor menu, modal, typed local GLB path,
  visible Browse/Use File selection, Read Clips and indexed real list
  selection. Real item IDs and clipped rectangles, actual enabled/disabled
  hover and press/release, not assignment through debug data.
- Real Stage A adds only one immutable clip, exact Project/Recipe unchanged.
  Changing selected row invalidates the prior Stage and disabled Bind cannot
  change source. Re-stage A reuses the same file. Actual SDL Bind under
  real bounded backend texture exhaustion must fail without descriptor,
  source-pose or target replacement. Drain only its actual owned texture
  handles and verify exact old viewport bytes. Explicit real Bind A
  saves a cold valid descriptor, actual renderer and nonuniform ordinary
  viewport owner/readback, independently sampled first-pose equality and
  preservation of an actual typed, unapplied placement manifest form after
  failure and success. Independent native raw-clip vs saved-clip pose equality at four
  times and actual nontrivial movement. No claim of Play or animated raster
  equivalence from the cold CPU sampling.
- Existing actual hitstop API explicitly saves a cue and real Editor
  OpenProject cold reloads it; those two are API stages, **not SDL cue
  gestures** (the separate scene motion marker operator has actual cue
  gesture proof). Real SDL Stage B, saved marker disables Bind; real Cancel
  preserves cue and leaves the immutable unbound clip. Explicit existing
  marker clear API and cold Editor reload; real SDL re-stage B (exact file
  reuse) then Bind B. Independent cold source samples and actual renderer,
  exact unchanged Recipe, rig, material, original clip and unrelated
  inputs, only motion field changes. Existing independent package closure
  collector consumes only B, not superseded motion A or the source GLB.
- CPU/graphics tests run separately; no native finite Play, actual bundle,
  normal OS window, hardware/FPS or artistic acceptance in this source slice.
  Existing actual scene marker finite Play/direct/relocated result and old
  player importer remain separate regressions. Require exact source and
  compiled target, preserve first failure; no gate relaxation or hidden
  synthetic UI fallback.

No actual compilation or execution claimed.
