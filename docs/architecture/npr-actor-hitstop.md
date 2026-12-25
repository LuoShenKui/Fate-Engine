# NPR actor presentation hitstop

Hitstop is a bounded pause in one actor's presentation, not a world time
scale. The cue carries a duration in whole 60 Hz authoring ticks (1–30).
Overlapping cues extend to the largest remaining interval without stacking.
The clock consumes wall-frame time; after a partial expiry only the unpaused
portion advances animation. The pose exposure clock and spring simulation
are held together. Root placement, input, Jolt steps, camera and listener
are not paused. Checkpoint restore clears the hold.

The native headless test uses a dedicated fixed-frame synthetic cue. It is
not triggered by sprint, input polling, or a made-up collision. Gameplay
event routing, per-action authoring, actual impact visuals and editor
controls are not implemented by this slice. Existing Smear history is not
given a hit event; it keeps its own effect timing.

The runtime gate runs the real Shino/Ozz actor at continuous and 12 Hz
presentation, each against the identical no-cue run. It asserts six held
frames, resumption, fewer pose publications and the same player/camera
trace. The clock's CPU gate also checks 60/120/144 Hz, reset, invalid time,
partial-frame release and bounded overlapping cues. Pixel-level and
production art acceptance are separate.

A second native regression enables the pinned VRM hair and skirt springs.
It gates the solver tick count independently from the pose publication
count: six hold ticks must suspend the linked secondary-motion chains as
well; after release, they react with no fallback, with the same camera and
root trajectory as the reference.

Scene-bound standalone clips may author a presentation cue in their Project
character placement, for example `"clip_hitstop":{"at_seconds":0.25,"duration_ticks":6}`.
The normal runtime consumes the marker once each loop and applies the hold at
the start of the next frame, after the authored time is crossed. Hold time
cannot re-cross a marker. This route does not create a hit, award damage,
or alter world time. Player-bound gameplay impact events and editing the
marker from a native editor control are separate work.
