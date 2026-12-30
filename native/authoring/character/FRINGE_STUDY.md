# Original F02 artist-editable asymmetric fringe technical study

This separate original source study replaces the seven old narrow
`Fate_Fringe_00` … `Fate_Fringe_06` paths with two explicit closed
quad surface sweeps under one original HairBase node. Broad sweep and
narrow sweep have distinct editable control groups, roots attach to
actual original cap, and both have independent paint UVs. Existing L04
side/back wrap, original head, face/eye/brow geometry, rig/IBMs, body,
material field and resolved image bytes stay exact. No user reference
pixels are consumed; no signed character or artist acceptance implied.

From the independent contact-passed L04 study directory, use:

```
blender -b --python author_original_fringe_study.py -- "$L04" fringe_cage_b05_f01_side_part.json "$F01"
blender -b --python audit_original_fringe_study.py -- "$L04" "$F01" "$F01/contact-review.json"
blender -b --python author_original_fringe_study.py -- "$L04" fringe_cage_b05_f02_clear_hem.json "$F02"
blender -b --python audit_original_fringe_study.py -- "$L04" "$F02" "$F02/contact-review.json"
```

The independent audit checks exact non-target mesh/morph streams, named
material/texture/image bytes and all rig palette/inverse binds, native
GLB preflight, exactly two closed connected components, degenerate and
nonadjacent self triangles (including both panels), face/head/eye/lid/
brow/ear/body/vest/collar contacts and retained wrap contact. Only actual
cap triangles at the authored root strip are permitted within a fixed
15mm proximity of actual source root points. All other cap/retained
wrap pairs are rejected. Pose matrix: 108 cases across original head
identity and body girth bounds with head, neck and body rotations;
blended-bone-relative triangle orientations and areas are checked.

## F01 rejected

Actual original Blender export `42d8e183fa2e5e7e71f54116fb47a55dbf581fe0e133d1ba8e9de65b790acf77`.
Face/eye/brow/body/wrap contacts were zero, but two nonadjacent actual
neutral self triangle pairs repeated across every one of the 108 poses
(216 total). The read-only independent BVH diagnostic localized both
pairs to the same broad medial lower hem, x −.032 through −.044m and
z 1.579–1.583m. They were not an inter-panel collision. Strict failed.

## F02 actual source contact pass only

F02 revises the explicit broad sweep terminal row diagonal course and
thickness, instead of weakening any gate or discarding the failure.
Actual 1,252 applied vertices, 2,496 triangles, two closed manifold
components, 30 inner artist cap roots, zero degenerate or neutral self
triangles. All 108 cases passed: zero skin/eye/brow/body/wrap contact,
zero nonroot cap or nonadjacent self collision, smallest relative area
.999546 and blended-bone-relative orientation .9999998; maximum actual
cap-root gap .571316mm. Exact unrelated stream checks and native GLB
preflight passed.

- Applied actual F02 GLB SHA `140b6999c64c21911f1f9c1273d5910a364641171941ef17fd131b7f130de38d`
- Actual editable cage Blender SHA `51adf39c3a545c7d87652aa9065ba83382efc0c55fbdb7271890acb77fd08e38`
- Actual applied Blender SHA `d05cf81a819269b93717c0a605b27c45907b2bcd5a22eb7be7d9f15367e44372`
- Actual independent contact review SHA `dae91b9df96984fd96af6d977cfb984d085f793db34aef99f382d9ae2956d3fa`

This is a structural gate and editable source method, not visual acceptance.
Actual same-pose native L04 versus F02 360° review remains necessary.

### F02 actual native visual comparison — technical study, not final art

Actual separate original B05 diagnostic Projects rendered with the
same archived `4caedc79` Linux Vulkan offscreen native room, executable
SHA `e7ca70f8f2e9264cf5a5dad14184bd68da2d412d695658ca5245779a9f339a83`.
L04 old fringe and contact-passed F02 each produced 24 uncropped 640×480
native frames defined by the original signed three Fidelity profiles and
8 azimuths (0°, ±45°, ±90°, ±135°, 180°). Scene, Recipe, identity,
material, every camera eye/target/frame, key lights, sampling and Fidelity/
ramp hashes matched exactly. Neutral bind, expression disabled and no
animation/physics steps matched. The whole-node `bind_world` digest and
count explicitly **differ** (74 vs 68), because the actual mesh node
inventory intentionally replaces seven nodes with one. The independent
source audit verifies exact named retained transforms and rig skin
palette/inverse binds; do not claim whole-node pose digest is unchanged.
Every file of the F02 native input closure was unchanged after capture.
The actual F02 raw native look review receipt SHA is
`d820ca0d5eec76b3bbb5a8712be597dafe1ed5a010a18b914aa69fbb684001dd`.

Each of all three profiles has actual changed pixels in exactly six
views; 180° and −135° remain pixel-identical, a useful real unaffected
region control. Bishoujo changed-pixel counts from front clockwise were
6,729 / 4,192 / 1,187 / 142 / 0 / 0 / 1,373 / 5,283.

Private actual eight-angle review: the front silhouette now visibly
sweeps asymmetrically across the forehead instead of the previous seven
similar jagged rails, exposing central forehead/brow and opposite eye.
Side and rear hair mass remain coherent. However the broad lock still
ends bluntly with visible cap transition in profile; no convincing
refined crown part or natural tapered wisps, face/whole style remains
unapproved. This is an improved artist-editable technical study, not
the final supplied-reference hairstyle or an accepted production
character. Raw native screenshots remain private; no source assets or
existing signed default were replaced by this diagnostic.

### Exact F02 UV0 and native source root map

The existing hair UV0 proof and exact export contact-map tools accept the
strict F02 role as a separate explicit kind, without reusing the wrap's
contact-area policy. Replay from the actual F02 study:

```
blender -b --python prove_original_hair_wrap_uv0.py -- "$F02" "$UV_PROOF"
blender -b --python export_original_hair_wrap_contact_map.py -- "$F02" "$UV_PROOF" "$CONTACT_MAP"
```

Actual F02 canonical `Fate_Hair_AsymmetricFringe_Study` / `Fate_Hair_Base`:
2,496 exact oriented UV0 triangles, 1,252 source vertices mapped uniquely
to 1,252 actual exported vertices (no UV split), all 30 selected artist
inner roots preserved. Exact contact-bound UV0 proof SHA
`d1dd993b392fc29b8e1aa9241d5725e8e3b85820cc1733018d6db5909f2e508a`;
actual native contact map SHA
`d3c14f9c6cb57d4d7676c2c87913a921624ad44ddf80b601e641c3c59668aa2a`.
The separate `fate.original.fringe-contact-map.v1` explicitly supplies
`cap_only_all_triangle_vertices_near_artist_root_points`, root distance
15mm; it does not permit any other retained hair, skin or nonroot cap
contact. Exact semantic retired node list is seven `Fate_Fringe_00` …
`06`, not inherited numeric mesh IDs. This source map is not a native
posed physics pass, final visual acceptance or signed default character.

### F03 higher crown/longer tapered temple attempt — rejected

Separate `fringe_cage_b05_f03_crown_taper.json` is an explicit copy-derived
artist control revision of F02 (original F02 SHA preserved), moving root
strips higher on the actual existing cap and extending/tapering temple
ends. Actual F03 GLB SHA
`a7e4fa268850cc271a385613ed67807287151f720fc518f5935d8aa5bd0ade0c`;
actual independent contact review SHA
`98c2fa94d65672a70d9ba26733343cc934ac588b9050ab90fbe126df471207d7`.
Exact non-target stream and native GLB preflight passed, all 108 skin/body/
eye/brow cases clear and cap-root maximum .800mm. However 11 nonadjacent
self triangle pairs in neutral repeated in all 108 poses (1,188 total),
plus 77 actual cap pairs beyond explicit 15mm artist-root contact zone
(8,316 total over 108 poses). Strict topology/posed layer gate failed;
no native render, no signing, no F02 or L04 replacement. The failed cage
is retained for exact diagnosis, not accepted art or a production asset.

### F04 single evidence-driven crown exit correction — actual structural pass

A read-only Blender independent BVH localization of the rejected F03
showed all 77 out-of-root cap pairs solely in the BroadSweep crown
(x −.0205 through +.0258m, y −.058 through −.022m, z 1.643–1.664m),
while all 11 self pairs solely in the NarrowSweep upper root
(x +.057–.062m, z 1.629–1.636m). There were no tapered outer hem pairs.
This supports a single coherent artist control-cage correction of the
actual cap exit, not relaxing the 15mm gate or perturbing the already
contact-clear free ends.

`fringe_cage_b05_f04_crown_exit.json` retains the exact F03 extended
tapered temple hem and adds explicit short outward cap-exit/support
rows plus aligned narrow root strip. Same builder/audit, independent
immutable original L04 source and F02/F03 source preserved. Actual F04
1,700 applied vertices, 3,392 triangles, two closed manifold panels,
30 exact inner source cap roots, zero degenerate and neutral self.
All 108 actual poses: zero skin/eye/brow/body/wrap/nonadjacent self,
zero nonroot cap (185 neutral permitted artist-root cap pairs), min
area ratio .999146 and orientation .9999996; maximum actual cap-root
gap .81484mm. Exact non-target streams/rig/IBMs and original-native
GLB preflight passed. No gate threshold changed.

- Actual candidate GLB SHA `3d3a81354124ea76198a95d3cd603666f9bc50870de125862ab80a3cbe8fc3c6`
- Actual editable cage Blender SHA `039c02c5284a275afc9b1c7b9a3228042c84e5a0a70644385a486276e085b3a4`
- Actual independent contact review SHA `eea615eac08457835b70b6507ffd4ccc84dd7e2ecd6e97d282147d072abd2956`

This is strictly a source-geometry contact proof, no actual visual
acceptance. Independent F02 versus F04 native camera review remains
required; F02 and L04 technical diagnostic revisions unchanged.

### F04 actual native visual review — rejected as selected hairstyle

Actual original F02 and F04 private diagnostic Projects each rendered
24 uncropped 640×480 images using the same archived `4caedc79` Linux
Vulkan offscreen room (executable SHA
`e7ca70f8f2e9264cf5a5dad14184bd68da2d412d695658ca5245779a9f339a83`).
Exact same 68 whole-node bind matrices and hash
`7499919e24029b69f207a5b7aaa472b9eb50bfca80e1a0f30c7eabd25a88484d`,
camera, scene, recipe, identity, material, signed Fidelity/ramp,
scene/actor light, sampling, expression and no elapsed animation or
physics. Actual F04 input closure unchanged. F04 raw look receipt SHA
`65ad7b027b054aebd70f08109a7aa6bfd6066fde49c3870324d8ded890a2eb10`.
6 of 8 views changed per profile: 180° and −135° remain pixel-exact
in all three profiles; Bishoujo actual changed pixel counts clockwise
6,188 / 3,983 / 1,535 / 175 / 0 / 0 / 1,482 / 5,184.

Private actual eight-view comparison shows improved crown/root continuity,
but the extended broad fringe now blocks one eye at an oblique angle
and reads as a blunt dangling flap in profile. The opposite lock has a
short vertical pointed end. The higher crown does not yet create a
convincing drawn side part. F02's overall face readability and cleaner
fringe are preferable. Therefore **F04 rejected as the next selected
hairstyle**, despite every source structural gate passing. No F04 signing,
physical composition, artistic approval or default replacement. Retain
F02 separate approved technical diagnostic, not final art. If a more
natural hairstyle is pursued, use an independently authored coherent
crown/fringe volume with deliberately art-directed face reveal, not
further incremental cap patching. Raw native images remain private.
