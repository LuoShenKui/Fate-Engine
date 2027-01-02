# Actual Standard Base static inspection selection — topology-only

This is a private, nonstageable static inspection subset of the existing CC0 Standard Anatomy Base V0 with the previously authored original curved iris pigment, not new anatomy, a production export, rig, animated character, visual style approval or final Fate face. No source save, geometry modification, render or GLB was produced in this step.

The candidate was the exact already reviewed material-only iris workfile (SHA256 `ad5cf3b0fbf4e2019fb41ce8efcef28a9800f368cc4e21c6872b75ed535e05a5`), derived from the official [Blender Studio Human Base Meshes v1.4.1 CC0 bundle](https://www.blender.org/download/demo-files/). Existing raw body geometry SHA256 `993306f67641f3a0ec6c78c43dba95aa6e0fa9857961c7d0ff03001253dae1fc` remained exact. All private selections and authoring files remain outside the repository.

## Actual source topology inventory and selection

Blender 4.3.2, fresh isolated background, one thread, verified actual 10,582 raw vertices, 10,590 faces and 102 source sculpt face-set values. The exact raw source graph was manifold. The actual raw geometry was examined as a private projected topology diagram from front, quarter, profile and rear, not a newly rendered character. The selected region retains the full anatomical head (including eyelids, oral structures, ears and posterior support), continuous neck, trapezius and medial shoulder surfaces, without lower torso surfaces. It was formed by review of the actual source face-set union and neighboring source face-edge adjacency; small isolated face-set islands within the head were included to preserve the real surface. The final selection is explicit source face indices, not a bounding box, fitted crop or an inferred runtime mask.

Actual selected raw topology:

| Property | Actual result |
|---|---:|
| Faces | 4,050 |
| Vertices | 4,076 |
| Edges | 8,125 |
| Connected components | 1 |
| Boundary edges | 70 |
| Boundary components / vertex degree | 1 / all 2 |
| Euler characteristic | 1 |
| Excluded face component | one, 6,540 faces |

This is one open disk subset of the original closed continuous body surface; no artificial cap, retopology or changed source mesh. The independent eyes are not part of this skin mask and remain complete.

## Actual evaluated level-2 propagation

The first invocation used Blender's invalid compact `-t1` CLI syntax and exited 1 before opening any source. Its raw log was preserved. The sole approved correction changed the invocation to `-t 1` with the identical source script and input pins in a fresh output location. The corrected actual Blender process exited 0.

A temporary FACE integer parent tag was assigned only in isolated memory. The complete original L2 evaluated source arrays were independently compared before/after tagging: exact positions, triangle and polygon ordering, vertex and loop indices, UVs, corner normals and world matrix. Every source polygon's actual child multiplicity matched the expected Catmull–Clark subdivision, and evaluated cross-parent adjacency matched actual raw shared-edge ownership expanded fourfold. The temporary tag was removed and the source modifier state restored; the pinned source workfile hash remained unchanged.

| Property | Actual result |
|---|---:|
| Full L2 body triangles | 338,720 |
| Explicit selected L2 triangles | 129,440 |
| Selected vertices / edges | 64,861 / 194,300 |
| Connected components | 1 (all selected triangles) |
| Boundary edges | 280 |
| Boundary components / vertex degree | 1 / all 2 |
| Euler characteristic | 1 |
| Each complete separate eye | 546 vertices / 1,088 triangles |

The actual selected triangle graph is a connected manifold-with-one-boundary open disk. Full evaluated source digest follows the existing static inspection serializer's exact canonical per-triangle world-space position, inverse-transpose normalized corner normal and UV algorithm. Eye geometry inventories are complete rather than cropped. The exact mask is an explicit list of actual selected L2 triangle indices bound to the source/full-evaluation digest. Its original file hash and sorted compact canonical serializer hash are distinct and retained privately; the source mask payload, IDs, coordinates and private paths are not published.

Evidence digests (SHA256): source inventory script `98a07a3b9837b1fcd5534505645e1d133a0e3e00f6331560b722bbfa20e5da03`; L2 propagation script `4ded790c8cb9a263b202146e6ef049e252101cc33bb114300a303181e7669541`; first pre-open invocation log `35cda764e33d0b8a0c446efa395addfd2445ede786d4fdf91d3a2b8bdfdae792`; corrected actual log `1c6827d153c56b7d988916eb1a29e772b1861a7a2328a2ce744f1459f75758b6`; corrected actual selection receipt `cbdd31333fe189c8fe70c62060d5dc660bccf6e80fdddf3e5a25e8a669dfda41`. The raw artifacts are not included.

The two independent evidence steps prove only topology selection and precise evaluated-source lineage. They do not prove material export, a native GLB, runtime rendering, a new character appearance or visual approval. Future static preview must independently validate the unchanged source, actual material/UV image data, exact explicit mask and complete eyes through the serializer before any native capture.
