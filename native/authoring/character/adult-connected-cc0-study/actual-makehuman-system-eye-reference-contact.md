# MakeHuman hm08 reference: actual system-eye mapping and rejected regional midpoint

This is a separate CC0 technical reference, not the Fate Standard Anatomy Base V0, a production asset, an accepted mature anime face, a stageable rig, or a replacement for the original authoring direction. The earlier regional midpoint rejection remains in force. No model was saved, rendered, transferred or signed.

## Pinned official source data

* MakeHuman v1.3.0 [hm08 base OBJ](https://raw.githubusercontent.com/makehumancommunity/makehuman/v1.3.0/makehuman/data/3dobjs/base.obj), SHA256 `8e761e6624b8f54536409135d1636da63b32486a90d4897f84e121d144f6fb4c`
* [Official low-poly OBJ](https://raw.githubusercontent.com/makehumancommunity/makehuman/v1.3.0/makehuman/data/eyes/low-poly/low-poly.obj), `783fe1e6331162c876520b4c2bed7a8ca06354ca15497e8ebd68bb1b59f4d3de`; [binding](https://raw.githubusercontent.com/makehumancommunity/makehuman/v1.3.0/makehuman/data/eyes/low-poly/low-poly.mhclo), `68582e28e9176cba7cfcf35208f671b6201b8d1bc95c32decff61a3160ec34d8`.
* [Official high-poly OBJ](https://raw.githubusercontent.com/makehumancommunity/makehuman/v1.3.0/makehuman/data/eyes/high-poly/high-poly.obj), `da2493215b708a344c33dc72f2a9a5b8fa985dcc5a70ad3b208995cf871da8e1`; [binding](https://raw.githubusercontent.com/makehumancommunity/makehuman/v1.3.0/makehuman/data/eyes/high-poly/high-poly.mhclo), `b183cfe37120ab726f9b3f2ea6cd3a64c44ce7b4bd91a77c841cf70c04f83a0d`.

The four eye data files explicitly identify CC0 and hm08. See the [official asset license](https://static.makehumancommunity.org/about/license.html), [base/helper documentation](https://static.makehumancommunity.org/mpfb/docs/assets/concept_basemesh_and_helpers.html), [body parts documentation](https://static.makehumancommunity.org/mpfb/docs/characters/bodyparts.html) and [same-version binding implementation](https://github.com/makehumancommunity/makehuman/blob/v1.3.0/makehuman/shared/proxy.py). No upstream executable code was imported or run for this verification. No private user reference was used.

Actual independent parsing verified low-poly 96 vertices, 86 polygons, 96 UV rows, and 96 distinct single-index source helper vertex bindings. The raw low-poly OBJ positions exactly equal those raw indexed helper positions. The adult data mapping has two components of 48 vertices/43 polygons, each with eight boundary edges. High-poly has 1,064 vertices/1,020 polygons, four open components, each with twenty boundary edges; its weighted triple bindings reference only the same 96 actual source helper indices. Maximum authored weight sum error is 0.00001, and authored negative weights were retained. The independent data mapping implements the documented weighted sum plus scaled offsets; it does not infer placement from the template object's origin. Both actual mapped eye asset positions remain exactly unchanged at the prior rejected bilateral eye-height midpoint. Neither mapped system eye is a closed volume in this source; no global signed inside/outside or artificial cap is justified.

Independent data-mapping receipt SHA256 `5ba21379e4f9be396f88fbf1283fb8565c53f5b1c424a8e6d2a430771bbdc90a`.

## Actual diagnostic

Blender 4.3.2 headless, one thread, used the same pinned neutral age-25 female macro and rejected bilateral eye-height2 midpoint (.225 each; no endpoint). The earlier helper eye test remains independently recorded (297→317 candidate triangle pairs per side, +35 new triangle/+15 new polygon-parent pairs; helpers are not production eyes).

This separate diagnostic instantiated the exact official low-poly eye surfaces by direct source binding, independently checked actual body/eye polygon order, corner UV data and indexed coordinates, and confirmed both actual system-eye geometry arrays unchanged. All source data hashes remained unchanged. The overlap witness compares triangle vertex identities and polygon-parent pairs. Actual noncoplanar edge/triangle intersection segments were checked for each overlapping pair with a length greater than 10 nm; the reported signed local nearest samples are selected skin vertices with strict triangle-interior closest points on the open eye surface (edge/boundary samples excluded). These local oriented-normal distances do not classify global penetration.

| Each side | Neutral | Rejected midpoint |
|---|---:|---:|
| Actual eye/body triangle overlap pairs | 285 | 305 |
| Actual polygon-parent pairs | 159 | 170 |
| Confirmed noncoplanar triangle intersection segments | 285 | 305 |
| Segment length maximum | 3.233 mm | 3.502 mm |

At midpoint, each side has 35 new triangle pair identities and 15 new parent pair identities, all 35 new triangle pairs confirmed by positive-length intersection segments. These involve 12 distinct body parents on each side. For the new-pair skin vertices, each side had 38 strict triangle-interior local nearest samples and one excluded boundary/edge sample, with extrema approximately −3.272 and +1.623 mm relative to the eye triangle normal. This is not a closed-volume penetration depth.

Five independent orthographic directions used the exact same 81×81 ray grid, 0.45 mm pitch, at both states per eye. Each visible eye sample set is one connected four-neighbor component where nonempty. Actual eye-first counts are bilateral front 542→590, near 45° 371→405, far 45° 323→353/354, near profile 52→54 and far profile zero→zero. These are geometric first-hit eye samples, not rendered iris or color visibility. At frontal aperture, skin parents directly adjacent to eye-visible rays form two graph components (36+1, total 37) at neutral and one component (39) at midpoint, on both sides.

None of the 12 newly intersecting skin parents per side was seen first-hit skin or directly adjacent to an eye-visible transition in any of these five views. Their anatomical ownership thus remains unresolved; an interior or posterior location cannot be asserted solely from these rays. The body source has no official eyelid semantic face groups. No intended-margin exception or relaxed pair gate is justified. The earlier helper rejection remains valid, and the actual mapped eye corroborates additional physical surface intersections. **STOP eye-height target; no later regional stage was run.**

Actual source SHA256 `c7cc5cd3322efaabfac399c45d841ca9eed0ab0852b7db0242b1801ca68597f6`; receipt `a5303699342384fa4a86820ab65cf22664fd98e820a4d299cbefb716b8da2238`; log `ce44836be320e50e3434ea81c4bbf7c31b11ebb616cb1ff7c948fcaa0b0e7cfd`. Actual exit 0 denotes diagnostic completion, not acceptance. The initial neutral receipt's fields named "new" are populated against an empty set during baseline initialization, not changes; only midpoint relative counts describe new pair identities.
