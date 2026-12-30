# Body-v03 separate native diagnostic: strict whole-body geometry PASS

Body-v03 is a separately reviewed private Fate original body with additional
pelvis/crotch support topology and local skin weights, composed with the
previously reviewed independent full head and apparel. It is not a replacement
of production B25. The previous [Body-v02 diagnostic](body-v02-native-skin-review.md)
remains a whole-body rejection: 0–6 nonarm inverse triangles per sample even
though its arm geometry passed. The old original B25 V1 and V2 remain rejected
by the original [arm integrity gate](original-native-skin-integrity-gate.md).
No geometry, physical or artistic threshold has been weakened.

## Actual independently admitted identity and strict native test

The separately Cooked native CharacterAsset GLB is
`dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9`.
The actual signed original material profile digest remains
`6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f`.
The baseline/V1/V2 relative Project descriptors have the same textual hashes
as those previously reviewed for Body-v02, but their resolved signed
CharacterAsset and dependency closures are different. Do not infer asset
identity from relative descriptor bytes alone. No private asset is distributed.

- Project baseline `78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6`
- Project same-rest V1 `15ea1258f77f77c9ee996c8f04e1997355fa2b0f183b42746859a3f4ee071810`
- Project same-rest V2 `b9de438cda2c038d7ad2bc05a998bdcb293b7e02c24ef52069b2696bd1432d01`
- V1 resolved reviewed closure `c67ac37c352f750dc047eb8f2195215eba748879de8f47edc73bbc8b1467a2d6`
- V2 resolved reviewed closure `e9c741188b58a022c0f3727f61fea53e96bee816fff811d54f1f63e49a2f837f`
- Original Move `82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64`
- V1 Move `7cb582b53e320ee75229b0891a51a99c2c8b8698c5228f878d226841e16dfc48`
- V2 Move `4b726fb6971bd463585fc131b5003bf6c5eae3abca92ddb4cb913e501fca175a`

Actual native `Fate_BaseBody_v01` primitive: 7706 used runtime seam-split
vertices, 5924 triangles, 2532 arm-influenced triangles, 0 degenerate rest
triangles. All three separately reviewed same-rest motion Projects have
identical new body character/material digests, topology, bind positions and
source-index map. Each includes 33 true native Ozz / `SkinPosition` pure-Move
samples (17 key phases plus 16 midpoints), 99 samples across the three motions.
The independent Blender BVH uses these actual native vertex positions and
independent geometric normal transport, not Blender pose evaluation. Raw
nonadjacent pairs exclude shared source-vertex or bind seam positions within
1 micron; proper crossing remains distinct from potentially tangential or
coplanar pairs. There is no universal arm/hand contact exemption.

| Maximum across each sampled cycle | New baseline | New V1 | New V2 |
|---|---:|---:|---:|
| Raw nonadjacent whole-body BVH pairs | 0 | 0 | 0 |
| Confirmed whole-body proper crossings | 0 | 0 | 0 |
| Confirmed arm proper crossings | 0 | 0 | 0 |
| Inverse arm triangles | 0 | 0 | 0 |
| Inverse nonarm triangles | 0 | 0 | 0 |
| Inverse whole-body triangles | 0 | 0 | 0 |
| Low-area, degenerate or invalid whole-body transport | 0 | 0 | 0 |
| Minimum arm transported normal dot | +.974509 | +.951924 | +.820258 |
| Absolute arm + no new arm defect | PASS | PASS | PASS |
| Absolute whole-body primitive geometry | PASS | PASS | PASS |

This is an independently verified native whole-body geometry improvement
relative to V02. The original old-body V1/V2 still remain rejected, and
old/new topology face indices must never be compared as equal. This is
not evidence that the walk-like gait has become a good anime run, nor a
new visual acceptance of the head, hair, outfit, or chosen motions.

## Physical proof is separate (asset integration agent)

The actual native Cook contact selection was recomputed after the new
pelvis topology: body triangles 1280→1792, unchanged garment selection 1120
triangles, exact UV0 masked bytes/cutoff and named physical controls. No
old numeric physical cage index map was copied. The independent asset agent
ran the existing actual native CPU Jolt physical project gate on each of
these exact three private diagnostics, all exit 0, unchanged thresholds.
All had 168 logical / 336 physical ticks, 34 publications, 132 moving /
163 grounded frames, root 4.125 m, 83 support applications, pin/min-clear
residual 0, 168 cloth particles with 24 pinned.

| Actual physical metric | Baseline | V1 | V2 |
|---|---:|---:|---:|
| Maximum cage strain | .143285871 | .143285871 | .143285275 |
| Maximum mapped strain | .157436609 | .157436609 | .157437027 |
| Initial contact pairs | 9580 | 9580 | 9580 |

The V1 trace is byte-identical to the new-body baseline; V2 is not identical,
though still passes. Different original/new topology means these physical
values need not match the historical exact old B25 cloth trajectory.
A strict actual native raster/orbit/sole gate is separate and not claimed by
this report. Do not infer visual acceptance from the geometry or cloth proof.

## Reproduction and proof hashes

Run with the exact same independently admitted, signed private topology and
three reviewed moved-project descriptors. The already implemented strict
gate does not require code or threshold changes:

```bash
fate_native_original_skin_pose_dump baseline.project.json baseline.json
fate_native_original_skin_pose_dump v1.project.json v1.json
fate_native_original_skin_pose_dump v2.project.json v2.json
blender -b --factory-startup -noaudio -t 1 --python-exit-code 2 \
  --python native/authoring/character/audit_native_skin_pose.py -- \
  baseline.json v1.json v2.json proof.json \
  --review-all-body --require-no-new-defects --require-absolute-valid --require-all-body-valid
python native/authoring/character/check_native_skin_acceptance.py \
  proof.json --variant all --require-all-body-valid
```

- Exact archived native 4b33244a Project/motion/Ozz dump binary
  `e840e9b57df0d8aed4ad74a82c5989eb1b3459884ecb930f9abdc70f6f235265`
- Actual baseline native dump `7a45c886b2c2ec78b4cc9a77675fb42d6fc8285aa51ae59bb9c7e6a2c8a4a513`
- Actual V1 native dump `6fd706dd47f8f73c2f6246735f5a1fa1d4adde30b6c03df78071602cb7779689`
- Actual V2 native dump `62bf131464353c7a891cb6ae1d82eb8210a18299f92e939d8d6f58c8267a2a98`
- Actual single baseline absolute whole-body receipt
  `a100c5cc0d66144d31d0d1f290f5680a959a551c6c08abf74ac81277bdbf67ed`
- Actual single baseline strict gate log
  `e33e7a7922c63038e16bf1c947205e126f9ed083eccec0164a8db52c652df83a`
- Actual 99-phase strict all-body receipt
  `f048a950c4a0cc2c47dbc5dc9cfd8c31a95f44a100136b0eae04b522ee4488df`
- Actual triple BVH log `ca8f5bd571c4d06eed31f910e39e2cc4650627d87be126b12dddbcbe68dd4508`
- Direct strict arm + full-body acceptance log (exit0)
  `20c0fd6c4a110e1ad1ea88437a2b9df2e8b8f0501074a53dd8c90e21b365ea1d`
- Asset agent actual baseline/V1 independent native Jolt logs
  `6b42e752ec08254b451883b3c52a377a214eab9c5b6e45def02d4638fe844a19`
- Asset agent actual V2 independent native Jolt log
  `fd7e0ee2a248df5105e2cf45e5e45bc90110964f26a84b272feb744207a84556`

No geometry dumps, source art, images or raw asset files are released.
The reviewed diagnostic remains non-production and `artist_approved` false.
