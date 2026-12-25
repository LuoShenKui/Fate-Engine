# Native garment surface clearance candidate

The existing VRM spring solver guarantees bounded spring-tip contact, not
the intersection of the final skinned garment and skin mesh. On the pinned
CC0 Shino street sprint, exact submitted bone matrices, inverse binds,
weights, indexed triangles and source alpha-cutout classification exposed
65 of 168 logical ticks with intersecting triangles (4012 pairs total,
maximum 203 in one tick). The 30 and 40 mm spring hit-radius candidates
still had 65 affected ticks and altered support/sole traces. Neither is
an accepted correction.

The opt-in `garment_contact` material contract references a masked Skin
material, a pelvis, two direct upper/lower thigh segments, a bounded
bind-space body region and a waist taper, step, displacement and iteration
budget. Initial support is a shared, unmorphed skin stream with exclusive
garment indices. Invalid references, shared vertices, blend materials and
unbounded values are rejected. No change to signed source VRM, clip,
spring parameters, authored pose, physical root, camera, or other
material slots is necessary.

The original native renderer resolves the garment surface against the
actual submitted skin triangles, using an accelerated model-space grid
and the source alpha cutout. Only intersecting garment triangles drive
bounded outward displacement; coincident garment seams receive a shared
correction. Authored normals retain their original baseline and receive
the local geometric-normal change. The same corrected stream is consumed
by color, outline and cast shadow; held identical poses reuse cached
correction results. The residual count is explicit and never equated with
a pass.

**Evidence boundary:** a native C++ CPU review of the original exact 168
submitted poses reduced 4012 contact pairs to zero using a 3 mm step and
60 mm bound (observed maximum 57.61 mm); a separate Python intersection
review of the output agreed, verified other vertices byte-exact and
unaffected poses unmodified. This is not yet a native rendered,
editor/standalone package, physical hardware performance, or art
acceptance. Worst CPU timing was ~34 ms in a contended cloud process;
actual runtime overhead and silhouette quality remain gated. Native
material authoring, runtime A/B, GPU/pose/normal/shadow stability and the
full regression must pass before calling it integrated.

## Held exposure refinement

The initial surface-only solution had one authored-held transition
(frame 86) where a support-leg reprojection changed the correction field
by 29.829 mm even though the affected garment vertex's base position was
unchanged. Reusing the previous published exposure's correction as a
bounded seed for support-only updates removed that discontinuity in the
native CPU replay: all 134 held frame transitions below 0.01 mm, with
the 168-frame geometry contact total still zero. A newly published pose,
discontinuity, or explicit neutral frame resets/ignores the seed. This
preserves the intended 12 Hz drawn silhouette without overriding the
physics/support skeleton. The seed is always rechecked against the
current body; residuals remain explicit. Actual rendered temporal and
package acceptance remain required.
