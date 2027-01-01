# Standard anatomy Base V0: actual localized nasal pilot, rejected

Technical authoring evidence only, following the standard-base-first direction. This is a rejection report, not a new Base revision or an artistic, rig, native-render, or runtime approval. The accepted neutral direction remains unchanged. The official Blender Studio CC0 adult female anatomy source and provenance are documented in the separate Base V0 report.

## Exact evidence identities

| Artifact | SHA-256 |
|---|---|
| Immutable Base V0 authoring candidate | `ed8691a698ff36013a35dcd01ef8a6174b587f7129de3f5cc92d5c99207b97c7` |
| Base V0 source receipt | `5dc7d33f274278c37bd8407deb7bd6db31c37990d6c8a2767059f83f5d1a7523` |
| Actual raw neutral geometry witness | `993306f67641f3a0ec6c78c43dba95aa6e0fa9857961c7d0ff03001253dae1fc` |
| Nasal selection (existing actual indexed selection) | `b3ad6ec875e61d32e2038f52b86d4491ff18a1c0e0efa3d8ea6951e83df3e1db` |
| Orbital selection (existing actual indexed selection) | `2c9122fad366c080b3aeda9b2ab5a79c7044f0a8a9df1f38ab44ff7e73406a63` |
| Executed V3 nasal authoring script | `e557beaab4538a8f4781ee0391dbd7aa43be7189aeb958a5ed8efb53a956727b` |
| Actual rejected receipt | `cc07df1d0fcae5d726219f300564abf397cf2ba4b0ff969a788db455cf780fbc` |
| Actual rejected author log | `def5e6171f62e76db15e38c322cbfef457a7f72da2a1f5eed55832cee782595a` |
| Executed independent FACE ownership diagnostic | `d9a1efb8e0ce156a129c4b472eedcd3167c651a8f6f70bac8cb21eda3a35232e` |
| Actual ownership diagnostic receipt | `cb72062e487b112f3391780c63cc0b4bf59de9a26f30539d8e744a5d337becf0` |
| Actual ownership diagnostic log | `88f11b43479e8f4b2ce5c9810964ffd261ba75e4146bd1ee2a98603d85f70826` |

The original actual logs and receipts remain retained separately; these digest references do not imply their payloads, the private working file, or artist references are distributed here.

## Actual pilot

The predeclared operation was one local posterior tip/supratip adjustment (2/1 mm on the raw cage), not a stylized replacement face or a whole-body morph. The actual graph cut was a 30-edge nasal boundary with 136 interior vertices. It fixed the boundary and 27 basal/nostril support vertices, used the existing 668 orbital/lid and 480 oral/lip protected selections, and solved an interior bounded harmonic displacement in 139 iterations. 109 raw vertices changed, 10,473 remained unchanged. The Basis, UV/material state, world transforms, eye objects, camera state and Multires settings were unchanged in the actual in-memory review; original Base file was rehashed unchanged.

Nine real geometry samples were evaluated at weights 0, 0.5, and 1 on the raw cage and actual Multires levels 1 and 2. All sampled levels had zero **new** nonadjacent body and eye/body candidate pairs in the pilot review; this does not make the inherited source collision-free (131 inherited raw candidate pairs). The actual endpoint minima:

| Level | Max displacement (mm) | Minimum area ratio | Minimum orientation dot | Max outside nasal bounds + 5 mm (µm) |
|---|---:|---:|---:|---:|
| Raw | 2.000004 | 0.901692 | 0.940594 | 0 |
| Multires 1 | 1.369919 | 0.889047 | 0.984882 | 4.386548 |
| Multires 2 | 1.369919 | 0.881021 | 0.984810 | 15.377553 |

The prior strict outside-region tolerance was 0.1 µm. Four nonzero-weight evaluated samples failed it. Raw samples and zero-weight evaluated samples passed. Actual author command exited 2 (rejected); **no candidate workfile was saved and no images were rendered**.

## Independent actual FACE ownership diagnostic

The subsequent read-only actual diagnostic reproduced the same source, selection, changed raw control count and rejected endpoint displacements. It added a temporary integer FACE attribute carrying original face identity, with actual evaluated geometry/topology compared bit-for-bit against attribute-free evaluation at both endpoints. All original parent IDs had the expected child face multiplicity (original face degree times 4^(level-1)); actual child polygon counts were 42,340 and 169,360. Independently, child edges crossing different parents matched the complete original parent-neighbor incidence exactly, splitting each original shared edge into 2^level edges. Both endpoint mappings agreed. The attribute was transient; the diagnostic exited 0 without saving a candidate, changing threshold, or rendering. Original source and prior rejection remained exact.

The out-of-bounds movement corresponded to 25/134 evaluated vertices and 16/18 original parent faces at levels 1/2 respectively. Every affected original parent had minimum raw edge-ring distance from a changed control of 0, 1 or 2 (130/34/8 parents at both levels), supporting finite topological propagation rather than an arbitrary enlarged box. This does **not** establish adequate protection of the nasal anatomy.

| Locked raw region | Level 1 evaluated vertices touching parent faces / exact nonzero | Level 2 evaluated vertices touching parent faces / exact nonzero | Max displacement (mm), either level |
|---|---:|---:|---:|
| Orbital/lid (668 raw) | 2,936 / 0 | 11,568 / 0 | 0 |
| Oral/lip (480 raw) | 2,051 / 0 | 8,121 / 0 | 0 |
| Nasal boundary/crest (30 raw) | 312 / 186 | 1,120 / 747 | 0.235955 |
| Basal/nostril (27 raw) | 249 / 220 | 897 / 819 | 0.645823 |
| Neck/body below menton (7,185 raw) | 28,995 / 0 | 115,805 / 0 | 0 |

The parent-touch sets are conservative and overlap where anatomy shares faces. Critically, even the narrower set of evaluated vertices incident to **wholly basal/nostril protected raw parent faces** had 60/67 and 198/211 nonzero vertices at levels 1/2 (max 0.088587 mm). No raw face was wholly enclosed by the crest-boundary vertex set; do not mislabel the crest parent-touch metric as measurement of its exact evaluated boundary edge chain. The raw locks were exact, but the evaluated basal anatomy was not. This confirms that the first strict nasal pilot remains rejected, not a harmless bounding-box threshold violation.

A separately predeclared future control would need either exact evaluated crest/basal protection with an adequate fixed source control closure, or a genuinely different artistic intent explicitly addressing the whole nasal transition. Neither is tested or accepted here. Any such candidate needs exact unaffected orbital/lid, oral/lip and neck/body evaluation, full topology-bound support and independent contact/orientation checks, then actual matched visual review before any art decision.
