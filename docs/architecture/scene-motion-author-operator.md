# Scene motion author operator — bounded source-only acceptance fixture

This extends the existing disabled-by-default Linux/offscreen composed Editor
operator test flag, **not** the production animation system. No actual test
execution or acceptance is claimed by this source note.

The current supported import GUI is deliberately different from scene clip
marker authoring. `DrawLocalMotionImport` / `StagePlayerGlbMotion` stage same-rig
rotation-only GLB animation to player Idle/Move/Air/existing Sprint slots;
the user explicitly validates/saves player bindings. `DrawMotionAudition` is
read-only unsigned phase A/B, never an import or event cue. The existing
signed scene `DrawMotionPreview` supports exact scrub, playback cadence,
and, on an unbound non-routed standalone clip, Hitstop/Smear authoring.
`ConfigureClipHitstop` is a verified descriptor transaction; saved marker
time-crossing is consumed by the existing Native session, never by the raw
Editor scrub. Player Sprint/PracticeTarget effects are separate contracts.
There is no new generic timeline event language, clip editor, rig or event
type in this fixture.

## Reproduction scope and acceptance

Existing CC0 Shino pinned VRM (SHA
`1e177c1a7b14f783a9c48395831db8616260d3bddd4154cb2784b779adca49b5`),
existing one-second technical single-arm motion receipt (SHA
`d861387b036211b68859c29d218a5538de35e7e425fb5d6700b4d286e53f94e2`),
same navigation scene/material/Fidelity fixture and two exact existing spring
roots from `stage_character_render.cmake`'s authored-hitstop gate. Initial
fixture descriptor created by Python, not a GUI import; no new clip bytes.
Exclusive disposable generated directory, bounded input inventory SHA and
confined verified native reads before mutable Editor open. Existing composed
finite and active-Stop tests retain their separate unchanged branches and original limits; this separately pinned fixture requires
a larger single file budget (32 MiB total) for the 15 MiB Shino VRM.

Configure existing Vulkan offscreen and optional
`FATE_NATIVE_BUILD_COMPOSED_EDITOR_OPERATOR_TEST=ON` on an approved coherent
pin with `FATE_NATIVE_TEST_SHINO_VRM` set to the existing exact authorized
fixture. Build existing Room/Player/export dependencies and run
`ctest --test-dir BUILD -R '^fate_native_vulkan_scene_motion_operator$' -V`.
No normal-window execution. The same opt-in Room contains the narrowly
guarded test CLI; shipped Player must not expose that path.

- Real SDL offscreen gesture opens Motion Preview, selects 12 fps, saves
  cadence, enters 25% time in real Hitstop marker UI and saves default six
  fixed-step hold ticks. Draft cadence is not saved until explicit action.
  Independent cold Project and Python JSON verify only cadence and marker
  descriptor fields differ; same material, rig, motion and Recipe bytes.
- Actual signed scrub crosses the marker and reverses/repeats using the
  existing seconds control, compare exact published pose to independent
  existing native raw sampler at .125 and .5 seconds. Scrub is not the
  presentation event clock; repeat exact raw pose and unchanged source
  demonstrate the intended preview separation, not a new event dispatcher.
- Actual Run menu Play request; release Editor GPU/context, invoke production
  finite headless `RunEditorPlay`, independently require 132 frames and
  existing marker oracle: 2 cues, 12 held ticks, 24 publications, 132 actor
  frames, 120 spring ticks, zero spring fallback. Reinitialize ordinary
  Editor, verify saved state unchanged, submit existing UI Export Standalone.
  This is a finite actual return, **not** interactive live Stop.
- Direct and source-hidden relocated actual dedicated Player runtime consume
  the same UI-saved marker, independent closure and Player binary SHA, exact
  counters. Explicit test-only derived descriptor controls run continuous
  cadence (120 publications, same 2/12/132/120/0 counts) and no cue 12 Hz.
  These controls are not UI-authored. Existing invalid phase/duration loader
  negatives are independently retained on disposable descriptor copies.
  Preserve exact original source/fixture and package, raw logs, generated control/negative descriptor bytes and receipt; all inherited FATE_NATIVE_* variables are cleared before setting the explicit Vulkan profile;
  never lower the old counters. The receipt does not claim independent world
  or camera trace comparisons, physical OS/window/audio, hardware FPS,
  production-ready animation or art. If a precise marker or source/package
  requirement is unsupported, reject rather than forge an equivalent.
