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
