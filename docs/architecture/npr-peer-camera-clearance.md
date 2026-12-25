# Opt-in routed actor follow-camera clearance

Observed in the real signed mixed-rig street scene: the camera's target-to-eye
segment intersected the routed NPC capsule plus 8 cm clearance in 14/168
published frames, with a minimum distance to the capsule centerline of
0.0134 m. The static narrow-phase camera query does not include
CharacterVirtual actors, which do not own a simulation body.

The original camera settings, scene geometry, physics capsules, role poses,
occlusion, and authored orbit angles remain unchanged. Recipe
`follow_camera.avoid_peer_obstruction` is a boolean, default absent/false;
the native Follow Camera authoring panel supports Apply, Undo and Save using
the existing Recipe transaction. Selecting the engine default resets it.
The opt-in follow camera clips target lead and eye boom against the routed
actor's current vertical CharacterVirtual capsule with 8 cm additional
camera clearance. Its body position is not moved, rendered occlusion is not
bypassed, and the user's yaw and pitch stay unchanged. Opposite and clear
angles retain the old camera exactly. This is not a full animated-mesh
collision detector, stereo hardware certification, or automatic camera
director. The user still chooses their viewing direction.

Acceptance requires pure segment/capsule controls (caps, sides, misses,
invalid and translated points), real Jolt player/navigator tests, existing
Recipe save/cold-reopen/negative checks, and same native mixed-role 168-frame
A/B where the original 14 obstructing eye segments become clear and
unaffected original shots remain exact. Actor dynamics, garments, input,
poses, navigation, and all other rendering configuration must remain
unchanged. Full registered regression, original signed package, and real
editor authoring are separate. No final art or physical hardware claim.

## Native technical evidence

The real mixed Shino/Fumiriya project produced 168 frames in each mode on
the formal Linux runtime. Fourteen original intersecting boom segments at
frames 45–58 were reduced to zero; exactly those camera placements changed.
All other actor dynamics and eleven unaffected actual 1280x720 RGBA captures
were byte-identical to the original, and the one captured obstructed frame
changed. The guarded frame demonstrated a real framing tradeoff: the boom
jumped from 2.2 m to .789 m at onset; worst frame-to-frame change 1.411 m.
This is physical clearance, not comfortable camera motion. A spatially
continuous anticipation envelope is being evaluated independently before
replacing that opt-in behavior. The pure capsule, real routed character, and
existing Recipe save/cold-reopen/negative controls passed. Complete
168-test native regression passed in two planned groups (110 and 58) on
runtime SHA-256
`75ac1131b2b2a0269537b5131c22b11a211dc76d2e1e9eabf6daa691584a1eb2`
 (no failure or skip; exact registered names checked).

The signed 56-file relocated package (original source directory hidden)
replayed the same 168-frame guarded dynamics and twelve actual RGBA
captures, SHA-256
`22fe320f5ca15451f1078ed0d02d83f17c72a0fe93014cb3b8f9f12e4babfd98`.
The live editor authoring validation and smoother anticipation candidate
are separate work. Ordinary user art and physical device acceptance remain
incomplete.

## Continuous approach candidate

The hard-only guard produced a 1.411 m frame-to-frame boom jump in the
actual mixed-role scene. Keep the exact hard safety and unchanged authored
angle, but for the ordinary follow lens use a continuous spatial envelope
between 0.36 m hard clearance and 0.75 m anticipation. The closest segment
point to the vertical capsule axis is evaluated across cylinder and end
caps, using double precision; a smoothstep blend approaches the hard
contact shortening fraction and returns to the original boom. Only the
static-unobstructed part of the ray is considered. Close face inspection
retains the hard guard. Existing scenes with the option absent/false still
use the original camera.

The isolated candidate ran 168 actual native frames; 33 camera placements
changed, all original actor dynamics remained exact, no peer capsule was
intersected, and every unaffected captured actual image remained
byte-identical. Worst measured boom step fell from 1.4112 m to 0.2656 m
(81.2% improvement). This is a spatial comfort improvement, not a promise
of no close crop or of temporal smoothing for all speeds and rigs.
The formal integrated runtime must reproduce the isolated evidence and
pass the original registered regression and source-hidden package.

### Integrated runtime acceptance

The first focused run found an over-eager soft correction for a nearby
peer behind the camera ray. The hard capsule safety test remains first;
the soft branch now rejects a nearest point behind the ray. The original
native player-camera away-facing control and a new isolated negative
control passed after repair. Focused checks: 3/3.

The integrated mixed-rig control and candidate each ran 168 actual frames
and 12 captured RGBA images. Control is byte-identical to the hard-guard
baseline, and the candidate exactly reproduces the isolated soft result.
The same runtime executable passed all 168 registered regression tests
with zero failures or skips. The cloud interruption was handled by
verifying 95 completed detailed test records, then running the remaining
15 + 20 + 20 + 18 tests to XML completion. This is not a single
uninterrupted CTest run.

A 56-file signed project package was relocated with its source project
hidden; its 168-frame dynamics and 12 captured images matched the candidate
exactly (RGBA SHA-256 b3e1fdada79110bf053a2469492972db5c393787ccd1d0fe1ea8f75414311d11).
The physical cloth and authoring camera settings are unchanged. Software
Vulkan evidence does not certify physical-device performance or final art.
