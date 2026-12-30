# Original scene: distinct actor identities, cold restore and native owned stereo

This gate uses the signed recovered original B25 player/physical character in
the original street scene, and a separate Fate-internal original
standard/classic/pixie CharacterAsset. The peer is a nonphysical, static
scene actor in this test, not a routed NPC or a finalized playable character.
No private GLB/PNG or original source asset is part of this patch.

## Reproducible authoring/runtime gate

Enable the opt-in CMake module after native authoring/Python discovery:

```text
FATE_NATIVE_TEST_REAL_ACTOR_PROJECT=<original physical Project descriptor>
FATE_NATIVE_TEST_REAL_PEER_ASSET=<distinct original pixie CharacterAsset directory>
```

It constructs a new temporary copy for CTest. Explicit CLI can retain a
private evidence directory instead:

```bash
python3 native/tests/native_real_scene_actor_reload_test.py \
  path/to/fate_native_real_scene_actor_reload_test path/to/fate_native_room \
  original-project.json original-peer-asset-dir new-private-evidence-dir
```

Add `--render --single-log <actual single original runtime trace>` for the
full native pair orbit/stereo and exact primary trace comparison. The runtime
must have the pinned Vulkan/Rust World Kernel environment and the existing
strict original physical verifier's Python dependencies. The optional
render writes only to the private evidence directory outside the Project.
The cold-only gate and native pair render were executed separately on two
independent private fixture copies.

## Actual cold actor proof, exact cf6c362 runtime

- Actual authoring driver binary SHA-256:
  `12716006b16c6034c8117688330dc104b80d924df6dd2deb56f8cccedfa0ea23`
- Actual native runtime SHA-256:
  `52c0b1796be204aea86d191b8bf32ce2c90a85c257635227f8be45ecb05c681c`
- World Kernel SHA-256:
  `172bd814db52e2211aad78c6d4c7d379019ebf39184f3546de04c56def012bda`
- Original primary GLB:
  `f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d88312bd5d15d785422f1`
- Distinct original peer GLB:
  `58cb463cbaca5d95607126b485aa4645c48a2992e2890777cdfb6dcbecc2a3fa`
- Distinct peer signed material:
  `fc504b69f041d8d1641e6125cb19a9a187ac6ea4e2c0d77b04704ead0d6b85e6`

The independent primary and peer assets bind and cold-reopen under
stable peer ID `qa-peer-original`. Bind, placement edit and removal execute
through actual authoring APIs; separate native runtime processes inspect
each saved Project and the Rust World Kernel verifies disk save/restore.
At every step, 50 non-descriptor files remain byte-identical. Primary
identity, scene, Recipe, unrelated descriptor data and independent material
digests remain unchanged. Removing the peer exactly restores the original
descriptor bytes. Four negative controls reject preflight bind, second-peer
budget, preflight move, and unknown actor ID without changing the descriptor.

| Metric | Actual |
| --- | ---: |
| Separate author/runtime subprocesses | 19 |
| Native cold Project checks | 4 |
| Actual cross-process Rust save/restore checks | 4 |
| Unchanged non-descriptor files | 50 |
| Rejected transactional edits | 4 |
| Exact descriptor roundtrip | yes |

All four world files (before, bound, moved, removed) are byte-identical:
`78d8aa3355a46edb16a73849b02c1ee034bc32f2aa5c21545b31774ce671701b`.
World layout remains
`f15c228466e0d4373db8d048feb4423e4055b2eb68344becadfff477249f8abc`.
Completed cold gate receipt:
`02329475382a6c29d63bc818674cdd0154fea470f3080b4bc4ca52c41e3ad68e`.

## Actual native pair composition and isolation

On a second private bound fixture, the same runtime executed actual original
168 logical frames / 336 physical steps and 385.027605° continuous camera
orbit. Actual 12 mono/24 binocular captures verified hashes and **all twelve
owned two-eye same-GPU-frame submissions exactly matched the separate eye
replays**. The original strict physical and sole verifier passed unchanged.

Comparing to the actual single original B25 runtime proof, the primary
`Sole`, `Gait`, `Support`, `StreetCamera`, `StreetJoltCloth`,
`StreetGarmentContact` traces are byte-identical (168 rows each), and
`SupportSolve` is byte-identical (336 rows). The independent static peer
does not perturb existing primary gameplay, physical cloth, held pose
support or camera traces.

- Bound signed descriptor:
  `69c4b1f56a92fdd1dce46d53d0416beb11f1e47fdcec00c9c39239e24f38dbb2`
- Actual pair runtime trace:
  `fdd8880e62de516d9fedacdda437174afc35ac3ecad85fc73b6522551b343a48`
- Actual pair mono raw:
  `7e7a3c4a725ad616a32909598f32c64599dc39922a6553ce18323fefe44c4df8`
- Actual pair stereo raw:
  `2baf6195615b5a4a3e092a51a33bfbd1baa5d4840b5ddb61541bd1f1d9e3cbc2`
- Actual native pair receipt:
  `37bfbce08565c252b34b9e2f427b9a6d53e65b8a910891c8f27e4f1e4fa95a70`

Actual private captures show both original actors sharing the scene. The peer's
test transform is manually positioned above the road because it is static;
this is not ground support or routed movement acceptance. A practical editor
improvement is an explicit optional snap-to-walkable-surface action rather
than silently changing authored Y. Independent routed animation/cloth,
artist approval, hardware FPS and full product usability remain separate
acceptance gates.
