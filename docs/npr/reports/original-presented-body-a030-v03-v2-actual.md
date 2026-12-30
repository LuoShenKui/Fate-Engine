# Actual a03056e final presented-body V03 V2: PASS after exact fixture repair

**Technical final presented-body primitive geometry PASS. Artistic and
production acceptance remain false.** This is the exact existing separately
reviewed V03 V2 old-hair diagnostic with the original 12Hz pose / 60Hz
locomotion and legacy support path. It is not the new reviewed rolling-sole,
fullrun/Grip2, L04/F02 composition, or new face sculpt. Do not promote any of
those by this proof.

## Original integrated result and retained negative control

The pinned a03056e integrated 55-test run had 52 pass / 3 fail. Test
`fate_native_original_presented_body_geometry` originally failed before
**any presented-body sample or geometry verdict**, because the new test
harness filtered ambient `FATE_NATIVE_SMOKE_*` and forgot to explicitly
supply the already mandatory `FATE_NATIVE_SMOKE_SOLE_MATERIAL`. The exact
signed fixture already provides `Fate_BaseBody_Neutral` with distinct
actual sole markers and passed previous full native physical/orbit tests.
Native output was the existing explicit refusal:

```
Sole trace needs a bound player, locomotion, and distinct heel/toe mesh support.
```

Historical original failure log SHA
`06d5e0f9447da49a6da5954015f57fde79bfee792992562629a5e2ce9089b8df`;
no snapshot existed. Historical existing-output negative passed, log
`d9f9e47644af785314e940984b930feb86a21df0a5e9c3ca1cad474ba45cb844`.
These results remain recorded. The other two failed a030 tests were the
separate trigger two-tick compose regressions; this proof does not replace
or retroactively mark the integrated 55-test suite passing.

The correction supplies only the exact existing sole material in the
positive test, retains the original missing-material refusal as a negative
control, and preserves the existing-output negative, native runtime and
strict actual-body geometry criteria. No signed asset or engine binary
was changed/rebuilt for the independent correction rerun.

## Actual corrected independent run

Same immutable integrated a03056e runtime, shipping companion and Rust
kernel, with exact private reviewed V03 V2 Project and original signed
material, old-hair body identity:

- Editor runtime SHA `43519fc004569aa6f01456a898dea58e0dfa73974516084db9ee2d7af541a4ce`
- Player runtime SHA `b226e91364729c164dfaf5ddd8040eb7fc6d81bc70b9b43bf056f2abf014f74c`
- Rust kernel SHA `65a697113e3a93f0ec0ae075f7143161410672f6d08b0a46b2baff706e357320`
- Signed V2 Project descriptor `b9de438cda2c038d7ad2bc05a998bdcb293b7e02c24ef52069b2696bd1432d01`
- Actual signed V03 body GLB `dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9`
- Original signed material `6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f`
- Actual signed reviewed V2 Move `4b726fb6971bd463585fc131b5003bf6c5eae3abca92ddb4cb913e501fca175a`

Run the corrected existing opt-in CTest's Python driver with archived
runtime/player, Blender, actual signed V2 fixture, fresh private output.
This independently runs the same steps as the registered test. Actual
editor program exited 0 and submitted all 168 frames. The recorder sampled
exactly the declared 25 logical frames of the actual CPU submitted body
primitive, post-blend/IK/support/held pose; evaluated positions in the same
renderer TU on the exact published pose matrices and unchanged skin kernel.
No GPU readback is implied. No alternate body stream, camera corrections or
body garment-overlay exclusions were silently permitted. Actual runtime
material/pose scope was valid. The resulting 7706 used runtime body
vertices / 5924 triangles / 2532 arm-influenced triangles, no bind
rest degeneracies, were analyzed by independent Blender BVH plus the
original geometric normal transport and area/inversion thresholds.

| Actual final presented body metric | Maximum/observed |
|---|---:|
| Complete submitted runtime frames | 168 |
| Exact predeclared selected snapshots | 25 |
| Adjacent selected held pairs with byte-equal matrices AND positions | 9 |
| Distinct changed-selected-pose events | 15 |
| Selected frames with live blended state | 22 |
| Raw nonadjacent whole-body BVH pairs | 0 |
| Raw nonadjacent arm BVH pairs | 0 |
| Confirmed whole-body proper crossings | 0 |
| Inverse whole-body triangles (including nonarm) | 0 |
| Low-area / degenerate / invalid transport triangles | 0 / 0 / 0 |
| Minimum weighted transported arm geometric normal dot | +.823645487 |

The verifier observed idle, moving, and airborne live states, plus actual
selected grounded frames and within-sample live blend coverage. Live
state/weights are explicitly not claimed to be the pose weights of an old
held actual exposure. The nine actual adjacent held pairs are
0→1, 10→11, 11→12, 12→13, 13→14, 15→16, 145→146, 146→147,
147→148. This is **not** a pure-Move sampled substitute: geometry and
matrix data come from actual renderer presentation after support/blend.
All original strict arm and absolute whole-body geometry checks pass.

The actual shipping player independently ran the same supported 168-frame
headless smoke with the editor recorder environment variable supplied.
It exited 0 and made **no diagnostic output directory**. The complete
168-row Camera, Expression, Sole, Support, JoltCloth and GarmentContact
traces and 336-row SupportSolve trace are byte-identical between the
editor instrumented path and shipping player. The recorder has not altered
actual presentation/physics in this case. The existing-output negative
preserves the sentinel unchanged, and the explicit missing-sole negative
reproduces the former a030 refusal log **byte-for-byte**, with no snapshot.
The deliberately removed-sample negative also rejects with the exact
missing/rearranged schedule message and writes no receipt. All were actually
executed, and the corrected whole driver exited 0.

## Reproduction and actual proof hashes

```bash
python3 native/tests/native_presented_body_skin_gate_test.py \
  /archive/a03056e/fate_native_room /usr/bin/blender \
  native/authoring/character/audit_native_skin_pose.py \
  "$SIGNED_V03_V2_PROJECT" --player /archive/a03056e/fate_native_player \
  --output "$NEW_PRIVATE_PROOF"
```

Actual complete [strict presented-body metric receipt](original-presented-body-a030-v03-v2-receipt.json)
`51ea0272a7caf9b0e38e8eff574e314724d83400a997219919b27d4eb90e3492`
contains exact schedule, sampled geometry counts, held/live coverage, source
identities and no artistic acceptance. It contains no raw vertex arrays or
private images, which remain private separately. Additional actual evidence:

- Native actual final snapshot (private positions and matrices)
  `dda9ca61e596aa8de5ba3f300b928a1de3de59d366ce5f21f531e016061a7446`
- Actual editor runtime log `128b85a7efd7c90e7251e337779af128da6969865cb19c0224f5d19d02511073`
- Actual shipping player log `9dd91be6d33d2d97794b5c75ddebc954321c667dd4c91734e86dab19c698676d`
- Actual negative missing-sample log `40bf4ccea77699652e737d556d54089293f1dabff988589245f2db3d68434cc9`
- Actual negative missing-sole-material log (same as old failure)
  `06d5e0f9447da49a6da5954015f57fde79bfee792992562629a5e2ce9089b8df`
- Actual negative existing-output log
  `d9f9e47644af785314e940984b930feb86a21df0a5e9c3ca1cad474ba45cb844`
- Actual corrected full driver log (exit 0)
  `c167fae3a84d8fe83081e7527647cbeb766ae9ea083679db5efea1b482675ac8`

No private raw pose, images, assets or source art included. Body primitive
scope excludes the separate face, eyes, hair, skirt, other garment meshes,
world support contacts and camera-specific geometry; unsupported alternate
body paths explicitly fail rather than being quietly ignored. This genuine
final body geometry pass closes the previous pure-Move-only gap for this
exact old-hair V03 V2 signed diagnostic. It does not establish the new
rolling pivot's actual foot contact migration, the unadmitted fullrun,
F02/L04 final hair contacts, visual quality or shipping production readiness.
