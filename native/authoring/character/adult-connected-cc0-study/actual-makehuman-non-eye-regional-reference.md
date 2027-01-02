# MakeHuman independent adult regional reference — actual non-eye composition

This is a separate official CC0 hm08 technical reference, not Fate's Standard Anatomy Base V0, a substitute production model or a native rig. The previously rejected bilateral eye-height target is excluded entirely and its actual rejection remains unchanged. No transfer, shape export, candidate workfile save, signing, or art approval occurred.

## Exact inputs and predeclared test

The same [MakeHuman v1.3.0 hm08 data](https://github.com/makehumancommunity/makehuman/tree/v1.3.0/makehuman/data) and [CC0 asset policy](https://static.makehumancommunity.org/about/license.html) were used: actual base OBJ SHA256 `8e761e6624b8f54536409135d1636da63b32486a90d4897f84e121d144f6fb4c`, selected age-25 female macro `095fe79694fa19e1fe98d93009ec116199bd524e081c640351a10eccf2cca1eb`, official zero-row average-weight/muscle macro `4ba5396ddabda448ece15650a566fbebfbb10239256ccb201e8f883429e12249`. No runtime MakeHuman code was executed. The original pinned regional source plan SHA256 `1c2d55bb22b5f823429aedce18cad6d4103d21224320f32ad060c967d74f2004` was used with its first (eye-height) step explicitly omitted.

Only these existing authored CC0 targets were applied additively, at their original predeclared weights:

| Stage | Target data | SHA256 | Midpoint / endpoint |
|---|---|---|---|
| Nose depth decrease | nose-scale-depth-decr.target | b46c35046c9c451b7ffe77acc0573bd945d7c6acaefe43d8c21912d4ce1a6e4c | .10 / .20 |
| Chin height decrease | chin-height-decr.target | acf83b5b7f2d6665f19d0d91205472878c23ab78b3f43d48420f75afe8e82818 | .10 / .20 |
| Left cheek volume increase | l-cheek-volume-incr.target | edb0bf9389aa7fd00f9d735603729b687b3899e9a6df0934ca14aa4d44574e27 | .075 / .15 |
| Right cheek volume increase | r-cheek-volume-incr.target | dfdde51eb34b3e2c70a4c0c9fe876339dd80ee6ec0fbb3f798e630af556f9695 | .075 / .15 |

The original [official low-poly system-eye OBJ](https://raw.githubusercontent.com/makehumancommunity/makehuman/v1.3.0/makehuman/data/eyes/low-poly/low-poly.obj), SHA256 `783fe1e6331162c876520b4c2bed7a8ca06354ca15497e8ebd68bb1b59f4d3de`, and [direct helper-index binding](https://raw.githubusercontent.com/makehumancommunity/makehuman/v1.3.0/makehuman/data/eyes/low-poly/low-poly.mhclo), SHA256 `68582e28e9176cba7cfcf35208f671b6201b8d1bc95c32decff61a3160ec34d8`, were checked alongside the existing closed helper eye geometry. The system eyes are actual independently bound open surfaces, not closed volumes or a native production material/rig. No global signed-inside interpretation or semantic contact waiver was used.

## Actual geometry

Blender 4.3.2, isolated headless one-thread, actual exit 0. Seven samples (neutral and three successive cumulative midpoint/end pairs) passed all geometry gates. Actual source polygons and corner UVs exact; maximum indexed position discrepancy 1.196e−7 m (source data vs Blender float32). Lower-body protected vertices exactly unchanged. Both helper surfaces and both actual system-eye surfaces exactly unchanged. No zero-area or nonpositive orientation triangle at any sample vs neutral or previous, on both actual evaluated tessellation and independent fixed source fan.

Four actual tessellation triangle identities change at nose endpoint (same original polygon/corner topology); the actual and fixed fan orientation/area gates both pass. Body minima:

| Orientation | vs neutral minimum dot / area ratio | vs previous minimum dot / area ratio |
|---|---|---|
| Actual | .908844 / .395533 | .964514 / .572908 |
| Fixed source fan | .884157 / .395533 | .957163 / .572908 |

The complete body (not just affected faces) was independently included in the nonadjacent self-overlap domain. At every sample and both actual/fixed triangulations: 30 inherited body candidate pairs, 297 inherited body/helper-eye pairs each side, and 285 inherited body/real low-poly system-eye pairs each side. Every system-eye pair had a confirmed noncoplanar triangle intersection segment. All new triangle/polygon-parent candidate identities **zero** vs neutral and previous, and independently confirmed new system-eye segment pair identities zero. Inherited overlaps remain; this is relative safety, not zero absolute intersections or approved anatomical contact semantics. Front actual geometric eye-first grid count remains 542 each side at every sample. Signed local oriented-nearest distances on the open system eye were diagnostic only, no global penetration claim.

Source data hashes remained unchanged. Actual source SHA256 `00b62710fe4dbbc9eaaa8ebb17984e48002e154fe0ff4819a2861413c6922b7a`, diagnostic receipt `d4230322fb1196a983c8c2b6b0ae0a0e9d91b162736c95337890d5711b374fec`, raw log `1b5d6dd533564b425c03389440b3d25281c9bd20fcdf464b8a6fa974f961314e`.

## Actual matched visual review

Only after all seven relative geometry checkpoints passed, six actual 720×720 Workbench clay views were rendered with the same orthographic camera for each matched pair. Helpers were hidden only for render; the exact actual low-poly system-eye geometry remained visible and unpigmented. These images are not product character/material renders.

| View | Neutral actual PNG SHA256 | Final actual PNG SHA256 |
|---|---|---|
| Front | f7f82e9bdb9e45e31f9e71ac60c10a8cd976cc4a84f4f9dc45970faae6e96b96 | d91ee95d46f6d0ad8303969a010102660d79a28a1b38184b9cc0040391c7b14a |
| Quarter | bb842afc1ea4fc8943b8b825ecbbdddd7fe0192a77d643394ceaf72ce500eee3 | 50610490ee8135618a2976156e8f39969aa51fb1dffa3ad7810ba9308d3534d6 |
| Profile | cc43986407ceb8a7bbc2a4974666ec039c070f48c83a385386125c302a69e855 | 6c3c6215ebe12026dd6c22daaecbb548fde921420a2863ad3ed7e01b2504063a |

Render receipt SHA256 `1977393a5b44bebdd64af8f1c411c63cb9e09f6a82413476365f9be1e6b6738c`. Independent direct visual review by technical artist and project lead: credible small nasal projection reduction, modest lower-face shortening and cheek softening, coherent adult head/neck and profile. The resulting face still reads as a clinical realistic anatomical head, not the required mature anime face. **Visual rejection as a style solution.** No further weights, eye-height retries or morph transfers were authorized. A neutral matched head-only evidence crop was prepared without retouching; imagery and model files remain outside the repository.
