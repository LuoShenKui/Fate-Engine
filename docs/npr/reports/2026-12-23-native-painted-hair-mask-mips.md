# Painted hair highlight mask: linear distance filtering and art candidate review

The authored painted highlight mask is a linear data texture sampled in
the existing hair shader, distinct from base color, alpha-cutout hair
textures and directional face field. In the original runtime it is uploaded
level-zero only. New signed per-band optional `mask_mips` enables a
separate linear RGBA8 area-average mip chain, keeping level zero exact,
averaging raw mask RGB independent of alpha, enforcing full exact budget,
and using linear min/mip filters for this mask only. Legacy default is
off, and face SDF/directional textures use their existing non-mip cache.
The author panel exposes filtering, not an unrelated texture replacement.
Isolated CPU checker demonstrates linear average 128 vs color sRGB
188, NPOT area overlap, transparent mask data not alpha weighted, exact
budget, original sRGB tests intact. Production native compile and
focused CPU/real Shino editor author 2/2 (3.82s); malformed nonboolean
mask field rejected.

Current selected support character project, same camera/motion: two
actual wide sequences 168 frames each, all 336 original hashes, identical
physics/pose/facial/contact/camera traces, all strict hand/body clear.
12 original high-resolution native sample hashes are also verified;
changed region 67,062 pixels over 168 frames, no more than 471 pixels
per frame. At normal 2.2m authored boom, changed-pixel mean absolute RGB
error against downsampled native 1280x720 reference rises 1.640 to 2.005.
This means the default enable candidate is NOT selected merely because
it filters the mask; visual difference is modest and reference metric
does not demonstrate improved fidelity. Near 1280x720 two 168 frame
routes, 12 raw hashes each, same camera/motion/physics, slight localized
highlight change; no claim of final art or anti-flicker improvement.
The farther actual camera reference and distinct authored hair mask
art candidates are being evaluated separately.

Alternate art path: the already reviewed CC0 Shino rig's painted spec mask
was used as an explicitly bounded UV ribbon, not a new arbitrary model.
The original binary image/geometry bytes are preserved. New appended
image data only; source alpha exact, geometry/UV/weight/morph accessors
unchanged, camera guard rebound to the new whole digest. Native author
tool reproduces the selected narrow asset byte-for-byte
a72b0eff710056fad1fda9a1f3e0c240d9843ac15dd0a65ef2c2b589ed762bc3,
rejects wrong asset digest/CC0 license/guard, escaping source and
overwriting previous candidates. Alternate double faint secondary
aesthetic variant also preflights.

Three actual eye-level orbit runs with baseline/narrow/double, all 36
sampled raw images verified and all dynamic traces, root/camera, expression,
hand/body/cloth and exposure byte-exact. The narrower ribbon is preferred
in manual review (more restrained, less helmet-like thick band); this is
an engineering art candidate, not final artist sign-off. Both derivative
assets remain separate. Selected narrow actual wide air360/walk168/
sprint168 verify complete original root/camera/cadence, all dynamic
including character and garment precisely identical to current selected
toe-support character, strict body/hand zero, no artificial hem and
all 12 samples each actually changed in the rendered hair candidate.
Cage/mesh .421513/.456416, .431516/.457685, .447098/.469763.
Actual multiple-mood comparison/independent package follows.

New mask-toggle author round-trip also preserves unchanged serialized
artist channels rather than widening or adding defaults. Actual isolated
original CC0 editor fixture with only patched material writer and revised
test compiled/linked and passed all malformed fields, checkbox-only
profile integrity and exact previous descriptor restore; official source
and full regression will follow after actual in-flight scenes finish.

The farther authored 7.2m starting boom (all other Recipe fields same)
also has actual 168×2 original images and 12 true high native samples.
All dynamic traces exact; changed region 23,544 pixels across 168 frames,
max 290 per frame. Changed-region mean absolute error vs downsampled
1280x720 native reference 3.2625→3.4765, again not an improvement on this
diagnostic. Retain default disabled for the selected narrow artwork.
The signed mip option remains an independently verifiable editor
mechanism, not a claim of better final art or proved temporal stability.

Selected narrow additional 7.2m native far route: 24 original images
verified comparing previous asset and chosen narrow, same camera/motion/
physics, all 12 compared samples contain real differences. Same
selected signed Project's mood cycle and no-switch control actually
run 168+168 frames, all 336 raw hashes verified, motion and physics
identical, 24 zero-light frames all RGB exactly zero and 24 restored
base-daylight frames pixel-identical. The artist candidate remains
a selection for follow-up, not final sign-off.

Official precise author CMake target's expanded JSON test initially
lacked its private json.hpp include. Fixed using the same existing
dependency include as other native author tests; production build and
CPU/actual author focused 2/2, 7.05s, no threshold changes.

Real native author GUI on the actual selected narrow asset: use a
canonical signed profile revision of identical float32 values; original
direct Python profile has several float64 spellings that canonical
JSON serialization changes, confirmed equal in every runtime float32
field. Toggle only painted-mask filtering on (saved signed revision
contains exactly the added boolean), cold restart shows checkbox enabled;
toggle off returns exact original descriptor hash and restores all
53 original files byte-for-byte, leaving only the new immutable revision.
Selected narrow disabled-mask Project then runs actual native Play with
Jolt garment initialized, V inspection and Esc return cleanly to editor.
The selected narrow descriptor is packaged for independent real full
route re-verification. No audio device present in cloud; no final artist/
physical GPU acceptance.

Final selected narrow native GUI-selected Project (default filter disabled)
packaged 49-file dependency closure, source directory temporarily absent.
Actual jump/run/stop360, ordinary168, sprint168: all dynamic traces
including expressions, rear swing and adaptive cadence, and all 36 true
original sampled raw image hashes exactly match direct selected narrow
candidate. Strict hand/body remains zero. The Linux native standalone
package is archived independently, not a separate rendering demo.

Final official Linux Release build: CTest XML contains 152/152 passed,
76 graphics, 6 review, zero failures/skips (512.95 seconds). The initial
test-target JSON include failure was repaired and the final build and
full regression passed without changing any gate.
