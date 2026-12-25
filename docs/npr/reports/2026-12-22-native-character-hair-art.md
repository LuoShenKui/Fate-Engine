# Native character hair art and expression/occlusion integration

Runtime code `60aca1f94a4177cd2e8573edc3aa1d681958d8de`, tree
`62018c61e457e47d9497ae04db960cb665059c38`, compiled Linux runtime SHA-256
`9024ba50b985066c7433cfa193b2ecd7099bf6327d67e761daa50fda41578a9d`.
The original native street, Shino and prior expression system are unchanged.
Source CC0 art candidate SHA-256
`7024176ea65503c8c6f23fe7af0917900476920d2c764ef839281fe6dd4e6c7b`;
selected new hair asset SHA-256
`a4315e63a938a9a23bd15b256c1267b315447cab834dfbf5e5691bd0733bde25`.

| Gate | Status | Actual evidence |
| --- | --- | --- |
| Source V02-N04 | pass | Optional signed UV-painted/view-responsive highlight and tint, bounded artist parameters; specific seven lower front locks only, append-only asset. |
| Compile | pass | Exact Linux Release 85/85 CTest, 32 graphics, 139.30s; signed material profile test includes 3 valid + 7 invalid hair art cases. |
| Legacy functional | pass | Default new shader 96/96 original native RGBA hashes exact vs previous expression runtime. |
| Technical raster | pass (software Vulkan) | Diagnostic default, off, muted; white gap remained when specular disabled, proving shirt exposure not shiny streak. 720p six native angles for old, anchored, painted and width variants; cropped full native images and raw hashes. New lower lock positions only 1,110 vertices (11,722 unchanged), max 2.819 mm, no upper hair/face/clip changes, source 16,815,548 binary bytes preserved. At +45° fixed shoulder ROI 710→351 bright pixels, 359 bright→dark, reverse 0; rear geometry diff zero, other geometry diff restricted below y451 in 720p image. This is local evidence, not aesthetic scoring. |
| Integrated run | pass (bounded fixture) | Selected artistic mask/locks full neutral orbit, timed-expression sprint orbit and four mood/low orbits, each 96 raw verified frames; camera, body/pose, physics and facial traces exact. 720p visual review confirms flatter band and smaller white gaps. User received actual before/after crop. |
| Expression and wall occlusion | pass (bounded fixture) | Original wall fixture X=.72 did not intersect the current route at old gates; failed, not counted. Re-derived explicit preselected X=1.55 with frames 28,32,36; clear/blocked/away controls for both walk and sprint: 42/0/42, 49/0/49, 37/0/37, reappears frame104 =28 pixels. All 168 camera/root/pose/facial traces equal; 24 A/B/A face samples in each of six runs, source 84 files unchanged. |
| Package | pass | 49 verified hashes, source folder absent, native 168-frame sprint replay with identical 506 physics/camera/facial/effect records. |
| Formal art and hardware | blocked | Hair band/silhouette candidate visibly more graphic, but remaining thin strands, side/front face proportions, iris/mouth detail, actual artist review, secondary rig real device and production performance remain independent. New physical window not verified by headless capture. |

Reproduce with `native/tools/author_shino_hair_candidate.py` on the pinned
source and `--mask painted --lock-width .30 --response .2 --strength .38 --tint .14 .24 .38`;
use original project native runtime with smoke headless 360° probes. Six 720p
diagnostic frames `26,49,60,71,82,93`, direct raw hashes; base legacy 96 mode
unchanged. `tools/review_shino_hair_sequence.py` checks raw frame integrity,
trajectory and separate geometry comparison. Explicit wall gates use
`verify_street_face_wall.py --wall-x 1.55 --gates 28 32 36 --walk-reappears 104 --sprint-reappears 104`.
The eye/mouth next art candidate is not included in this acceptance.
