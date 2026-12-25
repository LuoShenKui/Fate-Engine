# N130 — coupled garment opposite-edge strain

## Requirement and failure

In the original signed native street, a authored upper-body pose must remain compatible
with planted feet, published gaze, 120 Hz Jolt cloth, the signed under-layer
body/outer garment constraints, and the final submitted surface. The original
garment gate remains strict: maximum rest-edge strain < 0.5, existing bounded
displacement/tangential cap (5 mm), zero prohibited collisions, zero flipped or
out-of-range-area triangles, and transactional rejection/rollback. The frame
budget and collision limits are not relaxed to make an authored motion pass.
This is a functional/geometry requirement, not final art acceptance.

Real same-build isolated older solver rejected the exact signed B2 project at
frame 76: outer edge (5208, 5284) was already pre-strained to .544350624 and
remained at .544350624, although its triangle was affected by the radial
correction. It had 77 logical frames, 45 captured actual RGBA frames. The source
and corrected pose, world trajectory, camera, NPC, Jolt, markers and hand/body
contact trace prefixes were identical across 11 independent categories compared
with the patched full replay. Therefore the failure is attributable to the old
garment solver's projection scope, rather than altered feet or cloth clocks.

## Source change

The final outer-edge audit includes every edge of a displaced triangle. Its
tangential correction previously skipped an edge when both endpoints had zero
displacement, even when the third vertex of that triangle had moved. Include
the third vertex in the predicate, retaining all caps and final acceptance
checks. The existing solver remains responsible for the same signed geometry;
no new material, rendering trick, cloth solver, clip format or runtime module.
Only native/src/native_garment_layers.cpp and its focused test change.

The added synthetic opposite-edge control rejects .55000007 in the old solver,
whereas the patched solver accepts .485001 with roughly .65 mm movement at
each endpoint. The severe pre-strain still fails and rolls back, preserving
the input. Deterministic repeat and existing layer controls pass.

## Reproducibility and measured actual result

Source baseline is master 33d82da plus the verified cumulative archived
changes through N127, reconstructed as a local branch (original N127 formal
commit 3aba6ce and reconstruction 922d2c1 are distinct Git commit IDs).
Frozen actual binary SHA-256:
085dff9c882c571c0a15bd6c4843921afbb08e70e5a269e778e7ad49b59a9ed5.
Same-build old-solver control binary SHA-256:
a34ada9d1a2e3cc602ea95010da4a49ebb91fdba254a4daee8a5ad99c8d30a59.
Final formal binary SHA-256:
0d0abaafb6009945afbfb04adcc8f5ecf356ed8d6cd24a64a2c856ae45c807ab.
Both actual and formal use identical Rust kernel
7f619ae4770bc8c15c213d0cd53b1a44d02dec8e71823ffe519c816250a4aea3.
ELF load program headers, executable bytes, writable data and all other loaded
bytes are identical except GNU build ID and four ASCII bx compile-time digits.
The separate earlier archived build had small observed floating-point drift;
it is not described as an exact current rebuild.

The signed 40 mm stance control was replayed in old and patched same-build
native implementations. Both passed 168 logical/336 physical steps; all 37
measured trace categories, all 64 consecutive raw RGBA hashes, and the native
log were exactly equal (aggregate original raw SHA
d04961d6489d958e753ae360241ca7482a1a6121ec14bef94cc28cf635d137b9).

The same B2 authored upper-body project passes all 168/336/64 on the patched
native engine; at the old failure frame outer strain .485005617 < .5 with
both layers accepted, maximum outer strain .485014558 across the run.
Peak inner .449312627, cage .359676719, mapped .321109176; hand/body
residuals 0 and no topology retreat. The same-build old solver again
rejects frame76 (.544350624 > .5). Against patched baseline, 20 independent
trace categories and all 48 protected sole-frame markers unchanged (0.0m),
max actual steady head orientation delta .014479673 degrees (<1 degree).
All 64 candidate images changed from baseline, raw aggregate SHA
cc83ee7753f2b247aa08eb22c554ce3b0fe082d1f66cb52127363c8da10ebedd.
These are technical evidence of a repaired composition path only; the
artist's normal-speed review found the torso effect subtle, not final
anime pose quality.

## Formal and independent closure

- Focused real CTest: fate_native_under_garment_layer 1/1.
- Full Linux software Vulkan Release: 182/182 distinct tests, executed as
  two verified serial segments on the same formal binary (101 non-graphics
  in 301.31s and 81 graphics in 774.56s). Both JUnit files have zero failures,
  disabled or skipped tests, and the combined test-name set exactly matches
  the 182 registered tests.
- Original native stage tool verified the signed 59-file B2 package. With
  the entire source project hidden, the relocated final formal binary
  replayed all 168 logical frames, 336 physical steps, all 40 tracked
  categories and 64 actual original RGBA frames exactly against the
  frozen native candidate. Raw SHA-256 cc83ee7753f2b247aa08eb22c554ce3b0fe082d1f66cb52127363c8da10ebedd.
  The preserved failed control stays in the evidence.
- Final artist, product, physical device and sustained hardware performance:
  not accepted. No remote push or merge is implied.

## Evidence artifacts

All paths refer to generated evidence archives, not additional engine repos.

| Artifact | SHA-256 |
| --- | --- |
| Fate-N130-opposite-edge-CPU-fix.tar.gz | 899a8aaa8379cde43c1134f6d7172b63fdb54c7943ae9ff095f204a0eb146137 |
| Fate-N130-same-build-control-and-link-equivalence.tar.gz | a73782abe3b9689b25dcad93cbc2670e40cf1588e16a7b8b9ed07cb2f3a49d6d |
| Fate-n129-n130-baseline-front34-actual.tar.gz | aa33cca85c55a3fb40b5ce97dd19cdc51f63c07c4c067a221c5eb5488006429d |
| Fate-n129-n130-control-baseline-front34-actual.tar.gz | 9ef320aff663dff8c0175c2a17def0a3587d44e0b05c93737a44942d5f028a28 |
| Fate-n129-n130-upper-front34-actual.tar.gz | 0f15697112426abdb8d3bb5f7a054450806dc582a5ffaedb9c9e20beef5e0ae2 |
| Fate-n129-n130-control-upper-front34-partial-rejected.tar.gz | 5ea53caa674ea50eb22ae469fc098dc65a48edeced72e2645d47e6c70678b7ca |
| Fate-N130-upper-pose-actual-comparison.tar.gz | 55bb963aa921a03dfe3b46958db42c23123d6bc5f3c4404315f28445c4a52779 |
| Fate-N130-formal-182-regression.tar.gz | b8179d50ba83537f44b9fb78cb06fe446a5be2147f31448efbe8cbf3a08f1153 |
| Fate-N130-B2-source-hidden-native-bundle.tar.gz | 7e954b164c9a4b66ebde4e0a587a2be8d52a62c07d8ac7e5a19934b3576d681e |

## Repeatable gates

The native test uses the original CMake target and source:
```sh
ctest --test-dir build/native -R '^fate_native_under_garment_layer$' --output-on-failure
ctest --test-dir build/native -LE graphics --output-junit cpu.xml
ctest --test-dir build/native -L graphics --output-junit graphics.xml
```

The external archive uses original signed Project/Recipe and the original
runtime headless Vulkan entry. Its capture and manifest check tools are
included in the archived receipts. Do not treat any screenshot or approximate
source-space pose as an actual submitted native frame or final style signoff.
