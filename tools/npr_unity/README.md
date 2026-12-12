# Fate NPR Unity 6 host acceptance

This stages the **checked-in Fate Unity project** at an exact Git commit, with its own adapter code embedded in a disposable copy. It keeps production source and existing package declarations unchanged. The sample assets are the four existing procedural Labs.

Use Python 3.12+ and a licensed **Unity 6000.4.2f1** executable, with a graphics device available. The [Editor release](https://unity.com/releases/editor/whats-new/6000.4.2f1) lists URP 17.4.0 and Test Framework 1.6.0. Run from the repo root:

    python tools/npr_unity/accept.py run /path/to/Unity /new/path/npr-acceptance --repo . --ref COMMIT_SHA

On macOS, the executable is inside Unity.app (typically Unity.app/Contents/MacOS/Unity); on Windows use Unity.exe. The graphics step does not use -nographics. On Linux it may need a supported graphical display and driver. Use a new output directory for each attempt so stale results cannot count as evidence.

- Only stage: accept.py stage REPOSITORY COMMIT_SHA OUTPUT
- Only Edit Mode: accept.py edit-mode UNITY_EXECUTABLE OUTPUT
- Only graphics: accept.py graphics UNITY_EXECUTABLE OUTPUT --mode rendergraph
- Unity 6000.4 runs native Render Graph only. The legacy adapter path remains source-compatible with the older supported editor range but is not part of this acceptance.

Evidence in OUTPUT/evidence: exact SHA and fixture digests, Editor commands and logs, Edit Mode XML, resolved package lock, and before/after PNGs for face, eyes, hair, lighting, and 720p/1080p outlines. A repeated baseline must not vary by more than one digital RGB code per channel; an A/B pair must change at least 16 pixels without modifying the whole frame. Missing or skipped adapter test modules, an absent graphics device, wrong package lock, stale files, and zero measured outline differences block that stage.

These are **procedural host smoke checks**, not visual approval of V01–V10, visual validation with real characters, or a combined product scene. In particular, changed outline pixels establish a toggle effect, not line width, continuity, or occlusion. Until the pinned editor runs and emits evidence, the Unity states remain blocked. No target hardware performance claim follows.

A fresh host may invoke Unity’s API Updater automatically for official package-cache files. The copy is disposable; source fixture and adapter digests are checked before each capture.
