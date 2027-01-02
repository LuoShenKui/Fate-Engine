# Actual source-only face ownership graph policy unit verification

Exact tested source commit `288b7b35b4db78184d88c7efa0e49d90a23c19a4`, tree `84a06768b3722147e4170e96fea20c2effa7f9e9`. Both test and implementation files were independently extracted from that Git object to an isolated directory. One actual pure Python invocation (`PYTHONDONTWRITEBYTECODE=1 python -B test_face_ownership_graph_contract.py -v`) returned exit **0**, **4/4** unit tests passed in **0.855 seconds**.

| Actual unit test | Result |
| --- | --- |
| `test_raw_good` | PASS |
| `test_missing_or_nonmonotone_or_invented_rings` | PASS |
| `test_evaluated_graph_good` | PASS |
| `test_evaluated_spill_parent_float32_and_lineage` | PASS |

The synthetic positive case uses a closed periodic quad graph and independently declared connected 476-face region with outer and two inner boundary cycles of 88/8/8 edges. It requires an explicit zero guard, multiple ordered float32 transition rings and a nonempty core; the declared vertices and actual dense raw POINT scalar table are checked against separately pinned exact source/proposal/declaration bytes. The pure synthetic L2 topology model uses actual indexed graph data from the unit fixture, not a Blender result. The checks preserve exact raw-parent child multiplicity and cross-parent adjacency, exclude nonzero values on all excluded parent corners, and require nonzero selected core and transition support with zero support. Negative subcases include missing/invented or nonmonotonic rings, missing guard/hole boundary, outside core, wrong source/proposal/selection pins, excluded-corner spill, parent mismatch, non-float32 or nonfinite scalar, missing full-weight core, cross-declaration mismatch, changed raw field/owner and incorrect evaluated scalar pin.

Exact retained evidence SHA-256:

- Implementation `face_ownership_graph_contract.py`: `7094a4ce2837f4d37b373986a17599e54c2aed5bff439fe07005d4213ea9acd1`
- Test `test_face_ownership_graph_contract.py`: `781674f1f5f3ba816990657820f128fda268e2ffbfb213f3a8fb168cc4b30ebc`
- Combined source manifest: `49f14d58e5f9518c3f97644e0132f647cc5c61e2e727901d3b329bafec62c322`
- Actual unit log: `154a54b85ba476a09001f2b5981ae794c98ddc299961d1ee1063526e8afc1178`
- Actual exit receipt: `9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa`

**Scope:** This is verification of the bounded pure graph-policy validator, not an actual human head, artist ring declaration, Blender modifier/POINT attribute propagation, GLB export or native raster verification. `dcc_interpolation_verified` remains false. Actual authored raw values and same-source full evaluated L2 evidence must be captured independently before any real character field can be accepted; this unit fixture cannot authorize a default face mask, private character changes, production admission or visual approval. No private source/coordinates, Blender file, GLB, image or mask is included.
