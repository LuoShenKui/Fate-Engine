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

### Actual L03 native visual review — artistically REJECTED

The exact integrated native 4caedc79 runtime (binary SHA
`e7ca70f8f2e9264cf5a5dad14184bd68da2d412d695658ca5245779a9f339a83`)
rendered the original repaired-apparel source and L03 study, 24 + 24
PNG frames (8 angles × 3 signed Fidelity profiles). All actual
frame PNG hashes passed, exact camera target/radius/FOV/eye coordinates,
scene/Recipe/material/Fidelity identities and authored light metadata
matched. Both used neutral bind pose and the original semantic
bone transforms/inverse binds were independently verified exact. The
full bind-world matrix count changes from 88 to 74 because 15 hair mesh
nodes were explicitly replaced by one; this is not represented as an
identical whole-node-array hash. Source/candidate actual look-review
receipt digests:

- Source `ae0b28a068eba73c303ef29ee8acd0a449ec544722d979dcfbb25166c6bf5089`
- Candidate `0da986db9c55afc6743998b15919cfd943f15bf249289cdc172cf34e8ec8df5e`
- Actual private eight-angle A/B contact sheet digest
  `9f778a7132c325ac9fcb83fa9d248a339ad21d96bfc2d2706fa9b819e4b2d1b0`

The first source capture stopped at 19 PNGs because the cloud tmpfs
was full; it had no completion receipt and was preserved as incomplete.
Only the assistant's own completed source worktrees were relocated to the
cloud workspace (old paths retained and Git integrity checked), and the
actual full A/B above was rerun successfully in workspace storage.

The result is a **technical contact pass and independently inspected
artistic rejection**. Side/rear gaps between narrow rods are eliminated
and hair reaches the shoulder-length contour. However, the shell reads
as an oversized solid cape/helmet—one broad stretched highlight, hard
transition at the old cap, flat hem and unchanged awkward angular bangs.
It is not the desired layered, flowing side-parted hairstyle. Retain the
deformation-safe editable base as technical art infrastructure, not a
signed character. Sculpt coherent broad asymmetrical lock contours,
tapered hem and genuine per-lock highlight/line art with the same strict
contact and orientation gates; never accept a mesh on numeric tests alone.

## L04 artist layered cage — strict contact gate passed, visual pending

L03's rejected cape silhouette was not fixed with another shader or
procedural texture. The actual L03 clearance diagnostic
`audit_original_hair_cage_clearance.py` re-evaluates the existing
hair/body at twelve yaw/pitch/neck/chest and body endpoint cases and
records the minimum nearest-skin clearance per original cage row/column.
The actual rear/hem gaps were 60–102mm in several lower columns, while
scalp roots remained 4–6mm from skin. Receipt SHA:
`d53e0a5e851d2873a1b62c3e9ac83b27b25cf28deb062c6e55672c18792d0db8`.
This is a diagnostic margin, not a replacement for strict intersection
and posed deformation tests.

The explicit L04 artist-editable cage
`hair_wrap_cage_b05_l04_layered.json` draws seven broad joined clump
columns with physically sculpted outer relief ridge/valley geometry,
more narrow asymmetric back/side volume, a deliberately varied tapered
hem and independent per-lock UV paint islands/phases into the existing
original HairBase artwork. No new image/noise/shader or procedural
swept tube is introduced. The cage boundary/tip artist groups are
explicit; stable cage coordinates remain separate from paint UV seams
for continued artist editing and clearance review. Root attachment and
the exact L03 neck/chest hem weight envelope remain. The old original
front fringe is still a separate known aesthetic weakness, not silently
accepted.

Actual original B05 L04 source replay and 108 full contact/orientation
cases passed:
- Applied connected closed manifold: 3,554 vertices / 7,104 triangles,
  53 explicit inner cap roots, no neutral self/degenerate.
- Zero skin/ear/body triangle intersections, zero posed nonadjacent
  self-intersection pairs, zero lower retained hair-layer intersections.
- Minimum actual posed triangle area ratio .534402 and blended-bone-
  relative orientation .907044; cap root maximum 2.261mm.
- Exact non-target mesh/morph streams, rig/IBMs, semantic material
  and original resolved texture/image bytes; actual native GLB preflight.
- Actual triangle count unchanged after export; explicit independent UV
  islands split the native export from 3,554 to 3,938 vertices. This is a
  seam split, not a change to source cage topology. Export attributes
  remain original POSITION/NORMAL/TEXCOORD_0/JOINTS_0/WEIGHTS_0.

The editable low-poly cage .blend SHA is
`e48a35ea766608cdee592a06f8d9d15e6c669eaac3687dbf339357cc2e7c8fe3`.
Applied unsigned L04 GLB SHA
`a4ce6bc2d152433a75b987495c1ff64f38a9e5ef9a408d7c8c1daca21a0d331a`,
strict contact receipt SHA
`ed68fccdc53d17be94dbe5ea6ce126b05e9493cbe848d17f948dabc0b6821a9e`.
These are actual Blender geometry/deformation results, not a final
appearance pass. The native 360° silhouette, intentional paint marks
and hairstyle coherence still require review; do not sign or merge a
production character on numerical results alone.

### Exact artist source-to-export UV0 proof (L04)

Use the existing binder triangle-corner correspondence on the actual
applied Blender study, not just numeric UV bounds:

```sh
blender -b -t 1 --disable-autoexec --python-exit-code 2 \
  --python native/authoring/character/prove_original_hair_wrap_uv0.py -- \
  /private/contact-passed-l04-study /private/new-uv0-proof.json
```

Actual L04 proof verified all 7,104 oriented triangles / 21,312 source
corners, 3,554 applied vertices / 3,552 polygons / 14,208 UV loops, 384
source vertex seam splits → 3,938 exported vertices, exact named
`Fate_Hair_Wrap_UV0`, canonical HairBase original material/node.
Source UV topology SHA
`3d5b56576f98a1f7469de54498117e589a87a9a3702eb3e27dbe2e14c703611f`,
neutral geometry SHA
`a087ae7a30303f6451e934fdd471d13da5534ec23c22df02a9d734bd7d753db7`,
actual exported stream SHA
`5303b1905cf0ecedde6982a77965a3a24265ed5aef90013953f89277b586f693`,
triangle correspondence SHA
`c7deb42aef653aaa0a38082c265357f0797cdee584d3a03627e5766ca6798ab4`.
The unsigned original GLB remains
`a4ce6bc2d152433a75b987495c1ff64f38a9e5ef9a408d7c8c1daca21a0d331a`.
This proof anchors the actual applied geometry and UV0; it does not
implicitly approve a later hair material, new signed v3 composition,
or final character art.

### L04 actual same-pose native visual review — technical candidate only

The existing archived Linux Vulkan room, source pin `4caedc79`, binary
SHA `e7ca70f8f2e9264cf5a5dad14184bd68da2d412d695658ca5245779a9f339a83`,
rendered the L03 and L04 private diagnostic Project copies. Each has 24
uncropped 640×480 raw frames: 0°, ±45°, ±90°, ±135°, 180° in each of all
three original signed Fidelity profiles. Actual geometry digest changed
from the exact L03 `ced7f342...` to L04 `a4ce6bc2...`; exact camera
framing, 74 bind matrices, pose hash, signed material, scene/recipe,
identity, Fidelity/ramp, artist/scene light, sampling and resolution
matched for every pair. Every original input closure file hash remained
unchanged. All eight viewpoints in each profile show actual changed
pixels. Native raw review receipt SHA
`67a896bbc7f2b42ddeb8fc38be9608705a1f8cdb3ee97ae291cf3f78f66838ea`.

Visual human review of the actual eight-view Bishoujo A/B: the side
silhouette is visibly narrower, and rear geometry has coherent broad
longitudinal clump relief and tapered asymmetrical scalloped hem rather
than a smooth oversized solid cape. The original broad stretched single
highlight is replaced by longitudinal clump paint. This is a material
improvement of the control-cage representation, sufficient for continued
artist-editable technical study (not final hairstyle acceptance).
The unchanged old fringe/crown silhouette remains angular and flat;
side silhouette still reads as a continuous curtain, with a small
cap transition detail and non-hand-drawn painted appearance. It is not
the natural flowing side-parted heroine target, and neither the L03 nor
L04 source should be accepted as final art. No original asset is replaced,
no physical template or production character is signed by this review.
Raw images remain private; the review was not an invented preview.

### Exact native-contact export root and adjacency map

For separately approved technical composition, do not transfer old numeric
mesh IDs or weld seams by approximate position. Run the existing contact-
bound UV correspondence replay, then exact artist-root/adjacency map:

```
blender -b --python prove_original_hair_wrap_uv0.py -- "$STUDY" "$UV_PROOF"
blender -b --python export_original_hair_wrap_contact_map.py -- "$STUDY" "$UV_PROOF" "$CONTACT_MAP"
```

Actual L04 applied source: 53 explicitly selected inner cap-root vertices
map to 59 actual exported UV-split vertices, and all 3,938 GLB vertices
map uniquely to 3,554 authored source vertices. The exact 7,104 oriented
triangle correspondence, canonical material/node, export stream and signed
contact-bound artifact digests replayed. The contact-bound UV proof SHA
`b8e43ff00c12126b880b1de4193203ab09cbf271cb7485280199248f506dfdfb`,
contact map SHA
`fa058038cde2a308c640cbef4bc172ab2f43f76bf0cc92ed6968ce79e7d10bc3`.
This provides exact source adjacency across exported UV seams and actual
root selection for a subsequent independent native pose audit; it is
not itself a native pose or product quality gate, nor a signed asset.
