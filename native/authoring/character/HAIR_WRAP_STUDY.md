# Original B05 continuous artist-editable side/back wrap — study, not approval

The earlier V3 side plates improved the original stick-like rails but
still had 577 below-root intersections with the old back tubes, angular
short ends and a visible slit. This is a new coherent **single joined
side/back shell** authoring study, not an attempt to pass by weakening
interlayer contact rules. It explicitly replaces only the four old
side-lock and eleven old back-lock mesh roles, retains the exact original
HairBase material, cap, front fringe, head, facial assets, rig, apparel
and other geometry. The front boundary and continuous shoulder hem are
an explicitly editable asymmetric control cage; no procedural swept
tube, no generated reference portrait and no final visual approval.

## Editable source workflow

The L01 and L02 JSON files have identical artist cage point coordinates:
8 rows × 14 columns from the cap attachment neighborhood to the
asymmetric shoulder-length contour. The single closed low-poly quad
shell has 224 control vertices. The Blender study writes
`editable-cage.blend` with the standard artist-editable subdivision
preview and explicit inner cap-root strip, and a separate
`applied-study.blend` and diagnostic GLB after applying **only** the new
hair object's subdivision. Other source mesh modifiers, material images
and morph streams are not altered. L02 differs only by an explicit
artist-editable Head/Neck/Chest skin weight envelope; scalp roots remain
fully Head-bound. It is linear skin support, not a physical spring solver.

```sh
blender -b -t 2 --disable-autoexec --python-exit-code 2 \
  --python native/authoring/character/author_original_hair_wrap_study.py -- \
  /private/strict-B05-apparel-support-fit \
  native/authoring/character/hair_wrap_cage_b05_l02_weighted.json \
  /private/new-wrap-study
blender -b -t 2 --disable-autoexec --python-exit-code 2 \
  --python native/authoring/character/audit_original_hair_wrap_study.py -- \
  /private/strict-B05-apparel-support-fit /private/new-wrap-study \
  /private/new-wrap-contact-review.json
```

The independently loaded source preflight verifies actual new role
inventory, exact unchanged node hierarchy/transform, non-target
geometry/morph streams, rig joint palette/inverse bind and named material
parameters + resolved image bytes/sampler metadata. The exporter may
reindex material/image arrays after merging hair objects; compare their
resolved semantic content, not old numeric indices. Candidate native GLB
preflight is required. The review must pass closed/connected manifold,
zero degenerate/self-overlaps, actual root support, 108 sampled head
identity/body/neck/chest pose cases, zero skin contacts and zero retained
lower hair-layer intersections. It additionally verifies posed
triangle area and orientation relative to actual blended bone transforms
and no posed self-intersection or lower-layer contact. A control cage,
source study GLB or contact report alone does not authorize signing or
art acceptance. Review actual controlled native front, ±45°, ±90°,
±135°, rear only after the contact gate is satisfied.

## Actual L01 original B05 study — rejected

The real editable cage and applied topology built successfully.
Native DCC preflight and exact non-target semantic content checks passed.
Actual applied shell: 3,554 vertices, 7,104 triangles, 53 explicit
root-strip samples; connected closed manifold, zero degenerate/self
pairs, attached cap max root gap 2.255mm. The merged wrap eliminates the
old below-root layer intersection entirely (zero; only actual cap root
attachment overlaps remain). But rigid Head-only shoulder-length hair
fails the real body contact gate: 36 of 108 posed cases, 4,302 body
triangle pairs in head yaw/other yaw. Neutral, head pitch, neck tilt,
chest lean were contact-free. Do not shorten it back into a helmet or
disable body/pose checks. The cause is an actual hair-to-torso support
problem: long hair cannot follow the head as a rigid helmet.

L01 real study GLB SHA
`f472fa48ad6943ca50f65ee372e17faa89f155d7687555f5f3fff38a125e2ea9`,
contact review SHA
`4296749c466f35103e0fd747f8c03c5f71b204e6e0613f7df168e4f46a1afd59`.
No native visual review or signed character integration was performed on
this rejected study. User target remains continuous flowing side-parted
shoulder-length original hair, not this unapproved model.

## Actual L02 same-shape weighted wrap — rejected for posed self-contact

L02 retains every L01 cage point and thickness value; only the explicitly
artist-editable row skin weights differ. The identical root stays attached
to the original cap. Actual independent Blender review over all 108 cases
eliminated L01's body contacts: **zero skin/ear/body intersections and
zero retained lower hair-layer intersections**. Root max gap 2.255mm;
posed min area ratio .476, min orientation .788 relative to actual blended
bone transforms (no collapse/reversal). The strict newly added posed
self-intersection gate nonetheless rejected: 44 nonadjacent triangle
pairs in each of 18 sampled positive head-yaw cases (792 total). No
native visual approval or signing was performed on L02. Do not hide the
self-contact by checking only skin collisions, or weaken orientation/
contact acceptance. A coherent deformation adjustment/secondary rig
and successful strict rerun are required.

L02 actual study GLB SHA
`8d92fd544e15056c469d2759f2ccff041c18b3997e8ae58a89fad3c249b40f75`,
contact receipt SHA
`16c5ab2edced0ce17aed29248c371d6d1f150ed141cfeb004ee220092e9fded0`.

## L03 exact same shape, local hem support plateau — contact gate passed

The L02 actual fold diagnostic inspected the 44 nonadjacent pairs in
the positive yaw case without changing the input. All were localized
on the negative-side lower hem (rest z 1.401–1.416m, x −.153 to
−.164m). The actual involved subdivided triangles had varying small
residual Head weights (~.008–.042) and differing neck/chest weights
across the thin inner/outer sheet. This is a physical skinning gradient
issue, not an excuse to remove the self-intersection test.

The explicit artist-editable L03 cage
`hair_wrap_cage_b05_l03_hem_plateau.json` preserves **every** L01/L02
shape point and thickness value; the same root rows fully Head-bound.
Both lower rows use the same authorable Neck .20 / Chest .80 support
plateau, with smoother upper transition. The original rig is unchanged.
Use the same builder and independent contact audit commands above,
substituting this L03 cage for L02.

Actual Blender source replay and full strict review passed:
108 head identity × body girth × head/neck/chest pose cases, zero
skin/ear/body triangle intersections, zero nonadjacent posed self
intersections, zero lower retained hair layer intersections; smallest
triangle area ratio .512076, smallest actual blended-bone-relative
orientation .907760, cap-root maximum 2.254949mm. Connected closed
subdivided shell 3,554 vertices / 7,104 triangles, 53 explicit root
samples, zero neutral self/degenerate. Exact unchanged non-target mesh/
morph streams, rig/IBMs, material role and resolved texture/image bytes
passed original-native GLB preflight.

- Actual L03 editable low-poly control .blend SHA
  `ac8ee2b4b48057ea73e60a4f3915c976ca9d9ee42aac24afb9d85f0e293573e5`
- Applied GLB source study SHA
  `ced7f342c30115448755eda11341c1c09c007e3b0c3c5b82956a46860badfc7b`
- Strict independent contact receipt SHA
  `8f8e0c279b3bae6d0dfaae9d587bf829b4ed10a74d038d176d8ab0f968e7db9f`

This is a strict **structural contact gate** on the authored longer
wrap, not final artist acceptance. The study remains unsigned, visually
unapproved, and separate from the existing genuine v3 full-head body
composition. Actual controlled same-pose native 360° review is still
required to assess the shoulder-length silhouette, asymmetry and
front/back continuity. The artist skin envelope is not dynamic hair
physics or a production hair/cloth simulation guarantee.
