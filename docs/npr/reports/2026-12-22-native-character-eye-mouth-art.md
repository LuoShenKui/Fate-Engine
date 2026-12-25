# Shino native eye and mouth cel-art review

Asset-only review on the existing accepted hair runtime code `60aca1f`,
Linux executable SHA-256
`9024ba50b985066c7433cfa193b2ecd7099bf6327d67e761daa50fda41578a9d`.
Exact source asset `a4315e63a938a9a23bd15b256c1267b315447cab834dfbf5e5691bd0733bde25`,
review asset `f401ae96f1b34fc4f108cb8106deec88e5e6806db5f88171620f6dc29b23758c`.
Source author tool commit `fc9e19a` adds only an offline bounded art utility.
The same runtime 85/85 Linux regressions remain applicable to the unchanged C++
and shader build; they are not a new asset-specific test suite.

| Category | Result | Evidence |
|---|---|---|
| Source and asset integrity | pass | Existing CC0 model, append-only authored iris, sclera and mouth images (3), original 17,013,820 binary bytes intact; UV dimensions and alpha unchanged, geometry/rig/author morphs/hair/scene unchanged. Warm amber iris retained, metallic lower bloom replaced with graphic iris values, palate/tongue and teeth flatter. |
| Native load/render | pass | Existing exact binary loaded actual signed profile and asset; six 1280x720 actual direct raster angles for neutral and full joy before/after with per-frame SHA on/off/on. Body/camera/expression/pose equal. Rear side 0 changed; front neutral 2,882 changed pixels, full joy 1,853; side and 3/4 changes local to eyes/mouth. |
| Integrated function and image | pass (bounded technical sample) | 96 raw frames each near neutral, moving timed-expression sprint, low-angle four moods. Same camera, physics, pose and facial trace; 49/50/48 frames change, consistent with face being visible rather than changing behind the head. Four moods restore base. The actual static and blink comparison is not an aesthetic certificate. |
| Combination wall/reveal | pass | Reused explicit validated wall X1.55, positive control frames 28/32/36 and post104; both walk/sprint same 42/49/37→0, wall-away exact, 28 restored; 24 readbacks/case exact, 168 camera/sole/face clock records per case match. Original 88 files unchanged. |
| Independent native package | pass | 49 hashes and dependency closure, source folder absent, repeat 168-frame sprint with identical 506 camera/sole/face/effect records. |
| Formal visual / product | blocked | Real 720p comparisons show flatter amber irises and mouth, but smile-mouth currently crossfades out during blink; separate authored disjoint mouth support is next. Eye shape, art character quality, full-body motion aesthetics, actual desktop/hardware, other actor and shipping acceptance remain independent. |

Reproduce using `native/tools/author_shino_face_detail_candidate.py` on the
pinned hair review, `--scope both`, in a new directory. Use actual native
headless morph capture, 720p six-angle and 96-frame orbit. The authored eyes
and mouth change textures only; no expression is faked in pixels. Use
`native/tools/review_shino_face_detail_sequence.py` for raw hashes, exact
trace and comparison receipts.
