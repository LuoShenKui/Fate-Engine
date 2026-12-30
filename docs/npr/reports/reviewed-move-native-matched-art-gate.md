# Reviewed Move: independent actual native same-frame functional and art comparison

This gate compares the existing original B25 physical Move and the candidate
artist-reviewed Move. Asset integration performed the actual Vulkan run on
pinned native runtime 4b33244a. QA independently re-ran the unchanged strict
physical/orbit verifier on exactly those captured native bytes, then compared
actual old/new native mono raster frames at the same cameras, logical ticks
and held gait phase. It does not confuse changed pixels, successful physical
checks, or authored keys with a better-looking run.

## Reproduce with existing actual candidate and baseline captures

```bash
python3 native/authoring/character/verify_reviewed_move_native_comparison.py \
  baseline.project.json candidate.project.json \
  actual-baseline-runtime.log actual-candidate-runtime.log \
  actual-baseline-captures actual-candidate-captures new-comparison-receipt.json
```

It checks only the signed Move link differs between descriptor documents,
both signed motion file hashes, exact protected native trace rows, both
actual raw mono frame hashes and per-frame visible pixel differences.
It invokes the prior unchanged strict actual physical/orbit verifier for
candidate raw mono and stereo evidence, and demands at least one actual
moving sample changed. The gate reports unchanged sampled frames as such.
It does not make artistic acceptance automatic.

## Actual verified functional result

- Baseline Move `82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64`
- Reviewed Move `7cb582b53e320ee75229b0891a51a99c2c8b8698c5228f878d226841e16dfc48`
- Candidate Project `5f0053fc996def3490eb743274bd614cb42cd19e0f040e0ff6b756eb1b07a8e1`
- Actual candidate log `76f5f97ac1f30ce8bec944acaf0c7ce9f05d0af6182c13737be08fd969cbc48c`
- Actual old mono raw `a726e0de8b93d1264b0a6f3a6b57c80e99b508d27dc0ea65732bc6770b75c77d`
- Actual new mono raw `57ff82588db8241e3ca30daebc1d541e19b25723ea3654535ddec9b47eee6cf0`
- Actual new stereo raw `8d08cc5ef911760538100615fc089d5ffab9c37532e15c7f220e0d1e0fa4b763`
- Independent candidate native physical/orbit receipt
  `1bb8883e0ffb2bc5c422fa44d8fe082ed2dfc8e949697c0a7cab941d7d9a8ff1`
- Independent comparison receipt
  `4fc19b6ccae26ec943b96b68ef8843ba8aaa3787f5c341fe87b85b0591a0a46b`

Actual 168 logical frames / 336 Jolt physical ticks, zero pin error, cage
0.118524373, mapped 0.168686748, leg clearance +0.00399182364m, every runtime
garment final residual zero. Original strict sole core ~2mm, transition
~10mm, both under original limits. Numerical original historical receipt
is exact. Old/new `Sole`, `Gait`, `Support`, `StreetCamera`,
`StreetJoltCloth`, `StreetGarmentContact`, `StreetExpression` (168
rows each) and `SupportSolve` (336 rows) are byte-identical. 385° measured
continuous orbit and 77 camera updates on held poses, 12 mono and 24 stereo
captures passed. Physical correctness is protected, not visual approval.

## Actual visible sampled changes

| Native logical frame | Exposed gait phase | Moving blend weight | Changed pixels / 921600 |
| --- | ---: | ---: | ---: |
| 26 | .350 | .877 | 15145 |
| 40 | .725 | .987 | **0** |
| 49 | .850 | .994 | **0** |
| 60 | .225 | .999 | 7262 |
| 71 | .475 | 1.000 | 8652 |
| 82 | .725 | 1.000 | **0** |
| 93 | .975 | 1.000 | 2000 |
| 105 | .350 | 1.000 | 14095 |
| 118 | .600 | 1.000 | 2439 |
| 140 | .225 | 1.000 | 10030 |
| 155 (stop blend) | .300 | .166 | 8711 |
| 167 (stop blend) | .300 | .037 | 4603 |

Nine of twelve native sampled poses differ, three are byte-identical at
the actual raster level. The change count includes shadows/lighting and
is not an artistic score. Actual cropped same-frame comparisons show some
meaningful side-view elbow/forearm lift at frame 60, but the open palm faces
up and the torso remains upright. Opposite profile frame 105 and oblique
frame 26 show relatively subtle wrist/arm/head changes; rear frame 71 remains
nearly unchanged visually. Front frame 40 and another rear/oblique sample
have no visible change at all. The running stance remains stiff with
outward-extended arms and splayed fingers; the user target is not accepted.

The candidate changed both forearms, the left upper arm, chest/head and
left finger tracks, but did not change the right upper-arm or right finger
tracks. Its cycle is 0.66666665s / 17 keys at 24Hz. The next intentional
key-pose art should cover the second half-cycle (especially .725 and .85)
as well as the first (.225/.35/.475), with opposing arm swings, coherent
bent elbows, relaxed curled hands on both sides, deliberate chest/shoulder
posture and believable run lean while preserving the signed protected leg
and physical constraints. These exact actual phase/frame timings and private
same-frame captures were passed to the technical-art agent.

Negative controls using stale baseline raw pixels as candidate and using
the same Move link instead of the reviewed revision both rejected; repeating
the verified comparison produced an identical receipt. No raw/PNG/art
asset is included. Functional gate passed; visual improvement is partial,
artistic run acceptance remains open.
