# V08-N09 native airborne one-shot acceptance

The original Air clock advanced and wrapped even while grounded. A given
takeoff therefore sampled an arbitrary clip phase depending on prior
idle/move duration. The signed opt-in `air_playback: one_shot` resets the Air
clock on each grounded-to-airborne transition, clamps to the last authored
key if the physical jump is long and holds the last airborne phase during
the landing blend. Existing default loop path is preserved. Neither
motion phase nor rendering drives physical movement.

Source: NativeCharacterMotion, native project parser, transactional player
motion writer and native SDL/ImGui editor. Reusing an unchanged speed or
blend value must not reserialize the stored authored decimal. Initial
strict writer test failed on that exact preservation test; the writer
was corrected and all focused cases passed. Invalid modes/types, stale
project, rejected preview, reset after takeoff, late clamp and second
takeoff are verified. Legacy pose paths remain on the old default.

Actual selected Shino signed clip is the pinned CC0 original Air clip with
arm lowering, duration remapping to 1 s and eight limb tracks adjusted
with a measured timed gesture (asset SHA256
a40203594076162d54ab6ba25c88279ede1e0e1dc788c8d52847874279eac44f).
The author tool reproduces exact old and new candidate hashes; original
rig/texture/other motion slots remain unchanged. This is an illustrative
rig-specific candidate, not a universal authored-animation retargeter.

Actual native 360 frames: two airborne episodes frames 0–4 and 240–293,
both begin phase 0, end .0666667 and .8833331 respectively, held during each
landing blend. All recorded world/camera/grounding and isolated selected
pose/cloth/support traces, including 12 actual raw frame SHA, match
exactly. 720 Jolt steps, 180 presentation exposures, cage/mesh strain
.421552/.456450, pin 3.73e-9 m, min capsule clearance -.014247 m,
no final body/hand triangle contacts, no artificial hem correction.

Real native SDL/X11 Player Motions checkbox enabled, saved only one-shot
field, cold opened checked, actual Play/Stop then disabled. All 102
original project/dependency files restored exact. Saved enabled descriptor
SHA256 dd687dd8d0a65b891361314fb2d003e33252f0320d9b1d907d27850d5e4b1875.
Independently relocated 49-file signed package with editor authoring path
hidden reproduced all 12 raw hashes and all phase and motion/cloth traces
for the 360-frame jump, and preserved camera/world paths plus strict
clearance for 168-frame ordinary and sprint probes (mesh strain
.457690 / .469761, zero body/hand contacts, no artificial hem).
Linux release full CTest 152/152, 76 graphics, 6 review,
zero failed/skipped, 407.16 seconds.

Artist, physical-device and real audio acceptance remain separate. The
airborne gesture is more expressive than the earlier floating arms, but
does not yet meet a production hand-drawn motion sign-off.
