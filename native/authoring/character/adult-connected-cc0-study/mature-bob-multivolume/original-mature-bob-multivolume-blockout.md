# Original mature bob: ten-volume artist blockout design

**Design-only proposal, no geometry generated.** The current Primary02 skin remains rejected (visible lower-lid/cheek facets and inherited absolute geometry failures); it may be used only as a locked spatial support for hair blockout diagnostics. Bob05's actual rejected shell and seven raised strips are a comparison, not an editable parent to preserve. Use the owner's mature side-swept bob guide privately only as a visual benchmark; never trace or import its geometry. The authorized Shino aggregate informs assembly, not dimensions, ownership or final silhouette.

## 1. Fixed coordinate and art conventions

Use the actual existing head's front camera, looking from negative Y toward positive Y; image-left is negative X, image-right positive X, superior is positive Z. Use **image-left/right** throughout, not ambiguous anatomical side labels. Before authoring fix a neutral front, 45-degree, side and rear camera set and record all matrices; show scalp/face support as neutral clay. No shadows, shell or hairstyle should hide the still-rejected skin. All guide points are proposed anatomical zones, not measured positions from any reference asset.

Goal: a grown-up, shoulder/collar-length side-parted bob with asymmetric sweep and controlled inward curls, heavier image-left fringe over the corner of the eyebrow, the image-right temple revealing some ear, soft staggered ends framing cheek/neck/collar. The outer mass must follow connected sculptural clumps, not a continuous helmet or symmetric box. The rear should be an organized wave of staggered wider masses. No straight common horizontal hem.

### Schematic root chart (not coordinates, not mesh)

Viewed from above, front toward top; seam is off-center toward image-right:

```text
                         FRONT / forehead
              Z3 left temple   Z1 frontal part   Z4 right temple
                    H03       H01 / H02           H04
              Z5 left lateral  Z2 crown ridge    Z6 right lateral
                    H06          H02 / H05        H05 / H07
                Z7 left occipital  Z8 rear ridge  Z9 right occipital
                    H08              H09               H10
                         NAPE / rear
```

- Z1 is a short curved side-part origin on scalp, not a center V-shaped notch.
- Z2 is a crown ridge parallel to the part, offset so adjacent primary clumps interleave.
- Z3/Z4 are hair-bearing temple scalp above ear, not skin on face or ear cartilage.
- Z5/Z6 are lateral scalp behind temples/above ears.
- Z7/Z8/Z9 are distinct rear scalp regions above nape; the rear ridge is slightly off-center in flow.
- Z0 (underlayer) is a narrow fitted coverage surface through front hairline, the two temples, occiput and actual nape boundary. It is *not* any lock root owner and must not itself be the principal visible outer contour.

## 2. Ten primary volumes (all sculptural masses)

Each curve is a manually adjustable longitudinal centerline with locally oriented width and depth planes. Closed clump sections should be broad and asymmetric when needed (elliptic/rounded wedge, not circular cable). At a minimum author named editable sections: **root**, **expansion**, **belly**, **turn**, **terminal taper**. A terminal may split visually through a slight surface groove, but do not add loose thin ribbon mesh. Keep distinct endpoints; front and side tips curl into or away from the face as designed, not identical downward needles. Length, width, depth, roll and taper remain editable per clump; no copied or enforced numerical dimensions from Shino.

| ID / root owner zone | Manual curve sequence (root → expansion/belly → turn → tip) | Coverage / hierarchy | Main visible check |
|---|---|---|---|
| H01 Hero sweep / Z1 | Off-center part → high broad frontal arc crossing image-left forehead → turns down across outer eyebrow region, not sharp bridge crease → soft cheek-side taper | First large asymmetric fringe; masks H02 inner border only, must not blanket both eyes | Front and 45-degree: flowing broad face framing, still clear eye |
| H02 Crown sweep / Z2, adjacent Z1 | Back-offset root along part → rounded superior leftward crown → broad upper lateral bend behind H01 → taper into H06 overlap near ear height | Visible crown/upper-left silhouette; a large volume, not an atop-fringe strip | Front, 45-degree and rear: no center V notch or detached raised arc |
| H03 Left inner curl / Z3 | Hair-bearing temple root → flatter broad inward cheek-facing belly → graceful curve around ear/cheek margin → inward curl at jaw/collar transition | Layer tucked under H01/H06 near roots, distinct face-facing terminus | Front/45-degree/profile: no strand through eye, no detached needle |
| H04 Right temple sweep / Z4 | Shorter temple root → side-swept belly away from part → over upper ear edge (not through cartilage) → soft tapered end just behind jaw | Exposes part of right ear and frames outer eye/brow, lighter visual side | Front and right profile: visible asymmetry, not identical bilateral hair |
| H05 Right crown-side / Z2 to Z6 | Offset crown root → broad upper right mass → follows cranial roundness into side → turns into outer-side H07 | Makes actual superior/right side boundary, hair direction rooted in part | Front and right profile: no shell-like flat crown plane |
| H06 Left outer side / Z5 | Lateral crown root → broad convex side mass behind ear → body bends with cheek/neck → curled collar-length terminus | Main image-left long side silhouette; supports H03, not same end height | Front/45/profile: varied inward curved ends rather than straight wall |
| H07 Right outer side / Z6 | Right lateral scalp → broad but slightly shorter convex side body behind ear → turns inward toward nape/neck → asymmetric soft jaw/collar terminus | Main lighter-right side volume; integrates H04/H05 and rear H10 | Right profile/rear: coherent overlap, no neck intersection |
| H08 Rear-left / Z7 | Left occipital root → broad rounded upper rear body → falls and curves beneath occiput → stepped tapered nape endpoint | Major rear and side/rear silhouette; overlap H06 and H09 in hidden regions | Rear and left profile: breaks flat hem with substantial lock volume |
| H09 Rear center / Z8 | Off-center rear ridge root → central broad asymmetric belly → gentle lateral lean under crown → staggered nape tip | Links rear-left/right without one central helmet or visible hard seam | Rear: directional broad flow, not mirror-split V or blank dome |
| H10 Rear-right / Z9 | Right occipital root → broad upper-right rear body → smooth curved flow beneath H05/H07 → shorter/longer unequal flank tip as silhouette demands | Rear outer boundary and nape coverage; overlap H09 behind visible surfaces | Rear and right profile: distinct taper, not straight skirt edge |

Near roots several clumps may overlap intentionally, but the visible exterior must have individually sculpted broad overlapping boundaries. H01–H10 all qualify as primary shape contributors: a lock may primarily define front face-framing rather than highest outer contour, but no lock is introduced only to add a highlight line. Final visible hierarchy can reduce count or merge a truly redundant mass after artist review; do not inflate count artificially.

## 3. Exact root ownership and coverage contract

Before any mesh generation, create a stable root request for each ID with source descriptor digest, actual scalp object/primitive, anatomical zone, and intended scalp-facing normal. In the eventual artist tool, each root must bind to one or more **actual source scalp triangle IDs with barycentric witness, exact source mesh digest, actual root center/surface offset and rest normal**. Stable ID names live in the authoring scene. Store separate root-region ownership and preserve through retopo; if scalp topology changes, refuse stale witness and author a new explicitly reviewed mapping. No root binds to head collider approximation, generic sphere, or HairBack as a substitute. Exact numeric triangle IDs must be derived from the chosen current scalp, not invented in this plan.

Root faces of neighboring locks can share intended scalp zone and have overlapping interior root wedges; record explicit expected ownership pairs and classify allowed *occluded* overlap by independent actual underlayer, scalp attachment, or hidden lock interior evidence. Do not accept overlap based on nearest center or planned root label alone. Distinguish:
- Root attachment: real scalp triangle and barycentric placement, exact source identity, deliberate insertion/clearance measured per lock.
- Underlayer: a fitted hairline-to-nape coverage surface with continuity along actual scalp. Follow real ear/hairline boundaries; near hairline reveal where designed. No exterior bulk and no requirement that every root meets underlayer.
- Lock volume overlap: near-root/interior overlap only when explicitly hidden by actual composed exterior and not invalid triangle orientation, unintended body/ear/eye contact, or visible penetration. Do not prohibit projection overlap (it does not imply physical contact); do not blanket-exempt actual mesh intersection. No skin/eye penetration away from reviewed root attachment. Every new contact pair receives region/owner evidence and remains a blocker if unclassified.
- Visible silhouette: verify composition with underlayer hidden and shown; major clumps carry actual contour, underlayer closes intentional gaps rather than creating helmet perimeter.

## 4. Authoring order and stop conditions

A. Lock the exact support and named root zones. No new render/mesh generation until lead approves blockout. When authorized, work with Primary02 only as diagnostic locked support, never as accepted product scalp.

B. Build H01/H02 as two adjacent broad volumes first; use actual root witnesses, front/quarter/profile views, and inspect their shared visible curve. Test meaningful hidden contact ownership. If they look like one raised ribbon and detached shell, stop and redesign. Do not add further volumes to obscure it.

C. Add H03/H04 and H05/H06/H07, then actual primary front/side silhouette and ear reveal review. Add the three rear broad masses, then review all four views with coverage-only underlayer. Refuse any early commitment to a complete hairstyle from a one-clump result.

D. Only after real 4-view clay silhouette approval, paint original longitudinal shadow/highlight shapes, check coherent flow and texture/alpha roles in actual rendered views. Rig and dynamics, signed Native Cook and full 360/stereo running remain later separate gates; no scope creep or acceptance by test counts.

**Visual rejection criteria (any one is STOP):**
1. In any view the outer contour is predominantly one smooth helmet wall, a near-symmetric rectangular shape, a V notch at crown, or a flat common lower hem. Secondary strips/tape/needle ends cannot substitute for overlapping broad primary volumes.
2. Near front/quarter/profile a lock reads as detached or floating from scalp, has visible open/bald seams not in intended part, kinked tangents, or a rigid repeated equal-radius cable. Tip taper must visibly blend into staggered curved endpoint flow, not spike beyond a shell.
3. Face framing conflicts with target: hair blanks both eyes, cuts through cheek/ear, or both sides have identical fringe and no purposeful temple reveal. Review the actual head as one coherent person; current hollow/poor skin is not repaired by hair.
4. Contact-free numerical mesh is insufficient if silhouettes or visual overlap look wrong, or if any intended root/hidden overlap lacks actual source/region evidence; no silent lowering of original orientation/contact criteria. Real dynamic clearance, eyelid/skin, and final native art remain separate gates.

No target numerical cutoffs derived from the reference. The measured source showed many volumetric owners sharing projected silhouette and near-complete projected overlap of its coverage underlayer; that supports this assembly principle only. A good mature short bob may need fewer or differently shaped volumes and must be original. The first useful next deliverable is an actual **two neighboring primary-volume** clay proof, not another complete algorithmic helmet.

Lead review: only step B (H01/H02 two-primary-volume blockout) is authorized for diagnostic implementation; no geometry, visual acceptance or production admission is claimed by this design checkpoint.
