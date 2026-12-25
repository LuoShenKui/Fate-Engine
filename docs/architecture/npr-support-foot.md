# Native NPR support-foot correction (candidate)

The 12 Hz animation pose is intentionally exposed for several display frames,
but Jolt, player movement and the camera continue to advance. A planted foot
must therefore be corrected after pose exposure, not by freezing the root or
retiming gameplay. The earlier lateral-yaw repair is the comparison baseline,
not a foot-lock implementation.

## Runtime contracts

- A walk pose publishes the actual Ozz normalized phase, walk blend weight and
  state. Retain this metadata with the selected base pose, including when
  spring simulation supplies the base. Do not read a live phase for a held pose.
- Assets will supply normalized support windows for each gait and a validated
  hip/knee/ankle mapping. When no valid mapping or marker data is present, no
  correction may run. An airborne, sprinting or insufficiently blended gait
  cannot use walk support markers. These conditions are separate from sampling
  marker phase and should be checked even between pose publications.
- The candidate primitive captures a world-space ankle target at support entry,
  blends correction at marker boundaries, limits displacement, and solves
  hip/knee/ankle positions without changing segment lengths or hip position.
  An explicit cut/reset is required on discontinuities such as teleport or
  clip replacement; do not infer teleport from camera movement.
- The primitive does not modify skin matrices or define the support surface.
  At integration, maintain authored ankle orientation and update leg
  descendants coherently, apply visual correction to a copy of the selected
  base pose, and feed the same result to color, eye mask and outline. Spring,
  Jolt and motion sampling must read the uncorrected pose. Preserve hitstop.

## Acceptance ledger

| Gate | Required evidence |
| --- | --- |
| CPU primitive | Deterministic target under held phase + moving root, correct release and wrap, bounded reach and exact segment lengths, opt-out/teleport with no candidate output. |
| Ozz contract | Moving phase matches speed-scaled clip and wrap, blend and gait state match the pose. |
| Runtime wiring | Native room paired disabled/enabled frame traces on Shino and Fumiriya, continuous and 12 Hz, phase markers included. Root, camera, gameplay ticks and base upper-body matrices unchanged. |
| Motion quality | On authored stance compare same-window foot motion and ground penetration on flat ground and during turns; report p95 and max, plus swing/landing, sudden stop and camera orbit with no visible knee flips or stepping pops. |
| Authoring and package | Marker/rig authoring and validation, save/reopen, independent package, disabled rendering exactly matches control. |

The first increment delivered the primitive and the Ozz contract. Asset authoring,
terrain behavior and visual gates are not delivered here.

## Opt-in native player candidate

A player Recipe can add `locomotion.walk_support` keyed by `left` and
`right`. Each side gives three unique GLB/VRM node names in
`nodes` (direct thigh, shin, ankle), `phase` as
`[begin, end, fade]`, and `max_correction_m` in (0, 0.12].
Both subtrees must be disjoint. Rebinding locomotion builds a new descriptor,
so the preceding clip's markers do not silently carry over. No default marker
values are assigned. This is a native project schema, not an editor workflow.

The native player copies the most recently exposed base pose and corresponding
Ozz phase, then applies each bounded world-space lock to that copy at display
rate. It swings the thigh and shin bases and translates the ankle subtree
without changing its orientation; the root, sampling cadence and input paths
are untouched. The same submitted pose is used for all render passes. After
leaving support it restores the original displayed pose. A jump, large actor
step, direction discontinuity, or hitstop restart clears the anchor.

The A/B capture tests prove changes in skinned shoe position using the
matrices submitted to the native renderer, with baseline root and cadence
held equal. They do not establish that the marker windows are production
quality, that feet stay on real terrain, or that steady-state drift is solved.

## Visual stride calibration experiment

Optional `locomotion.walk_cycle_meters` supplies the measured world distance
corresponding to one authored walk cycle. The walk phase advances according
to observed speed divided by that distance (capped at three cycles per second),
rather than scaling source clip length from the controller's nominal speed.
It does not alter speed, blend decisions, hitstop, sprint animation, or
pose exposure. Missing settings leave the existing calculation unchanged.
Compare the same grounded marker windows using native continuous poses;
report 12 Hz sampling coverage separately, because a shorter cycle can
leave fewer exposures inside the authored interval. Calibration is not a
substitute for stable leg-specific contact through held poses.

## Maintaining contact between pose publications

A reduced-cadence player with both an explicitly calibrated walk cycle and
authored support markers may use the continuously computed Ozz ankle as a
horizontal reference. The base posture and ankle orientation still come from
the published pose. The reference may make up for distance travelled since
the last publication, plus 15 mm tolerance, bounded to 180 mm. The authored
contact correction cap remains independent and unchanged. Current walk phase
gates support, not the stale phase of the held posture. The world anchor and
its phase fade remain corrective; airborne, hitstop, a checkpoint restore,
or a discontinuity clears them. Physics and camera receive no corrected data.

After choosing the final base or corrected pose only one upload occurs in the
normal player path. The CPU and real-rig trace gates distinguish between
preserving 12 Hz posture publication and correcting stance presentation.
Off-window swing, faster transitions, terrain, visual character quality,
and editor authoring remain separate acceptance gates.

A bounded held-frame handoff limits large horizontal corrections while feet
enter or leave the contact window. It may temporarily follow a reachable
target during release, but does not blend vertical movement or orientation.
A new source-pose publication or a discontinuity clears release. The explicit
release flag separates this handoff from an authored support claim. Measure
transition peaks as well as core medians; a passing median alone is not
evidence for acceptable walk cycles.
