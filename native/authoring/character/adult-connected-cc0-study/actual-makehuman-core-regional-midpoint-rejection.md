# Actual independent CC0 hm08 core regional study: midpoint rejection

Separate data-only adult reference on the previous pinned MakeHuman v1.3.0
hm08 OBJ and explicit adult female macro composition, not the Fate standard
Base. No MakeHuman program code, user-reference material, asset transfer,
or original source changes. The actual versioned official
[modifier data](https://github.com/makehumancommunity/makehuman/blob/v1.3.0/makehuman/data/modifiers/modeling_modifiers.json)
and [slider data](https://github.com/makehumancommunity/makehuman/blob/v1.3.0/makehuman/data/modifiers/modeling_sliders.json)
establish the individual artist-authored controls. Exact official target
files have CC0 and hm08 headers and valid finite unique source indices.

The fixed predeclared regional composition was deliberately distinct from
the rejected broad cartoon target:

| Ordered stage | Actual source targets and weight | Maximum source body displacement in stage |
|---|---|---:|
| Eye | eyes/l-eye-height2-incr and r-eye-height2-incr, 0.45 each | 1.305 mm |
| Nose | nose/nose-scale-depth-decr, 0.20 | 2.360 mm |
| Chin | chin/chin-height-decr, 0.20 | 1.980 mm |
| Cheek | cheek/l-cheek-volume-incr and r-cheek-volume-incr, 0.15 each | 1.419 mm |

Actual data-only cumulative max 2.360 mm. No nonzero body rows below
the established head region cutoff. Chin-width-decr was explicitly
excluded because actual source has a stray lower-body row. No
new arbitrary weights or alternate fallback. The actual neutral and
each ordered midpoint/endpoint were planned for strict source-relative
geometry/contact verification, then render only if all passed.

Actual one-thread Blender 4.3.2 source case ran to the first midpoint
and exited 2. The neutral body and two genuine source eye helper meshes
passed the source-relative baseline. At the eye-height2 midpoint
(effective 0.225 per side):

- Actual body polygon/corner UV topology exact, source indexed world
  position max absolute error 1.149e-7 m (original gate 3e-7 m).
  Actual protected lower-body evaluated positions exactly unchanged.
- No observed tessellation identity changes, new body self-overlap
  candidates, zero-area or nonpositive orientation triangles. Both
  actual and fixed source fan minimum normal dot 0.993925, minimum
  area ratio 0.845826.
- Both actual separate eye **helper** meshes unchanged in geometry,
  indexed source position error 5.829e-8 m. Their source-relative
  body overlap candidates each increased from 297 to 317:
  +35 new triangle pair identities and +15 new parent polygon pairs
  per side in both actual tessellation and fixed source-fan checks.
  Same result versus neutral and previous state since this was the
  first incremental stage.

Body self-contact scope was the fixed union of all body rows potentially
affected by the predeclared composition. Original source eyelash/jaw
helper target rows were verified as data, not promoted to a production
rig or rendered. The eye helpers are not the final fitted eye surfaces;
their BVH candidate pairs are not exact penetration distances or a
semantic eyelid margin permission.

**Stop first failed gate.** The rejected mid-sample has much healthier
body shape geometry than the earlier broad transform, but additional
unclassified eye-helper contacts remain. No eye endpoint, later regional
stages, save, render, art approval, or native admission. Do not relabel
this failure or tune weights. A genuinely corresponding source eye
surface and explicit margin/contact ownership must be investigated
separately before any different geometry acceptance.

Actual path-free evidence SHA-256: receipt
`44564e37d8cd7bf0b28b6fe904ebf0d2ad15d5d3e16b9ecb16853a14fa3680b1`,
log `64c63d5ce3eb7ab419a82e23cc215176c783c9c4603df42e63610692142a1601`,
executed source `2248ae19ba1309a4aa388ee6e5de6109a146bd17700118e9c042c49437306581`.
No private reference, source coordinates, mesh bytes or images included.
