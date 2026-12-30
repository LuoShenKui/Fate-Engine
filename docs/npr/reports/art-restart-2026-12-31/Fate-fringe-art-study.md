# Fate Engine hair volume study (2026-12-31)
Base: master handoff ed61d1ed732c80cf94f0f3c4a102136235870c18, Blender file SHA256 c95c7dd2eb1c1bfcbee87b19dc64ac04544be0cbc9a3ab080f16ca85e743c1cd. Blender 4.3.2 CPU actual 640×640 renders. User reference is privately supplied; not embedded here.

## Art diagnosis
- Earlier A16 fringe depth formula subtracts as much as 68 × 0.65 mm = 44.2 mm of additional depth from already forward artist control rails, producing a visor-like projection in profile and three-quarter angles. The original thin plate stack and asymmetric hair mass need shape redesign, not a shader-count increase.
- Reference has a smooth cheek-to-jaw silhouette, a coherent profile nose/lip/chin, larger natural almond eyes, and flowing side-parted shoulder-length hair. Current portrait still has angular mouth/jaw profile, undersized face features relative to reference, visible hair plate roots and overly dark internal separations. This study does not treat them as solved.
- V1 independently fitted every vertex to the scalp ray depth. Reject: changed projection but introduced visible front/45° layer intersections. Its zero degenerate triangles do not prove art acceptance.
- V2 shares a continuous depth displacement across the four fringe layers: same angular framing, same UVs, same face geometry and keys. Front stays effectively unchanged; three-quarter and both side silhouettes visibly reduce bill. Three main plates have zero head intersections before/after. Far underside retains pre-existing hair/head intersections and worsens (72→86 triangle pairs); contacts among plate layers remain. V2 therefore retained as visual study only; do NOT sign/cook it into game runtime or claim acceptance.

## Reproduce (Blender 4.3)
Fetch the exact baseline asset from the pinned repo path native/authoring/character/assets/fate-original-recovered-art-study.blend.
Run: blender -b baseline.blend -t 2 --python-exit-code 2 --python refit_fringe_v2.py -- OUTPUT_DIR
Baseline renders in V1 script. V1 rejected and V2 retained as research only.

## Archived study (not production)
The candidate Blender file and reproducible V1/V2 source scripts are under `native/authoring/character/experiments/restart-fringe-study/`. V2 archive asset SHA-256: `a497f364623a68b01777ad8ee0862a80fef9cf567609e1c7c9a4721e5ea8c4b5`. `Fate-fringe-v2-comparison.jpg` contains real offline views. The master art asset remains unchanged; this candidate must not be substituted for it or used by runtime admission until contact and visual quality are resolved.
