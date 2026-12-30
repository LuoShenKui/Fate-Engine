# Review-only new full-run source conversion (unsigned, not admission)

The original signed Move contains ten rotation tracks; the actual authored
full-run contains 38 named correction tracks with 17 samples each. All
six feet/shin/thigh tracks and other protected anatomy differ; the old
ordinary Move guard remains unchanged. New source duration/clock is
the same original .6666666455566883 seconds, quaternion loop exact.
Source root has both lateral (±20mm) and vertical (−58 to −5mm) channels
and zero authored forward travel. Silently dropping the lateral channel
is not conversion of this authored motion.

Actual independent Blender 4.3.2 review read the exact authorized
authored scene and signed Body-v03 GLB; actual 38 named rest/hierarchy
matches max local 2.3841858e-7 and global 3.2782555e-7, native armature
world identity; DCC root Rx+90 transformed through Rx−90 matches native
identity with zero root-frame error. Authored values are pose
**corrections**, not native absolute rotations: verified native rest
quaternion @ actual source correction. Both root channels preserved
as reviewed values, but not automatically installed or signed.

Final actual review exit 0; seven explicit independent negatives
rejected (missing track, forward root, dropped lateral, changed old
clock, changed native root frame, changed native hand rest, nonunit
correction). Exact final private metric receipt SHA-256
`f1578bac59b5889c4ebf52552b29494a176ebe0fd43b39f67be0747a6803be6f`;
actual output unsigned native draft canonical SHA-256
`dde578faadef802b79caa4b3878d2efa54e604fcd33ed7dc304195daf89ff6e9`.
An initial actual failure for an assumed DCC object name was retained;
the actual original named rig and native armature are independently
identified, not assumed to share object names. No raw matrices,
private motion, signed manifest or project mutations included here.

No full-run admission, current renderer contact, new root runtime,
physics, cloth, 360° or artistic acceptance is claimed. The separately
versioned reviewed lateral presentation contract and strict actual
runtime trace must pass before this draft can be considered for a
diagnostic native motion.
