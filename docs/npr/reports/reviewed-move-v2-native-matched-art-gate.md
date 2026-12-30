# Reviewed bilateral Move V2: actual native matched-phase comparison

Independent QA rendered the new reviewed V2 signed Move through the
same pinned actual native 4b33244a Vulkan runtime used for V1. No original
source assets or capture bytes are included. The original character,
protected legs/root motion, camera and physical contract remain the same.
Intentional torso/chest lean changes the actual waist guide response, so
physically correct Jolt/contact trace differences are expected. Do not
silently equate physical response variability with either an artistic pass
or regression. The existing strict original physical/sole gates remain
mandatory and unchanged.

For comparison to the original and V1 captures, the actual evidence auditor
now supports the explicit `--reviewed-waist-response` class and optional
previous capture stream:

```bash
python3 native/authoring/character/verify_reviewed_move_native_comparison.py \
  baseline.project.json v2.project.json actual-baseline.log actual-v2.log \
  baseline-captures v2-captures new-v2-receipt.json --reviewed-waist-response \
  --previous-log actual-v1.log --previous-captures v1-captures
```

Default comparison remains exact (the previous V1 receipt reruns
byte-identically). Default exact mode rejects V2 at the changed cloth trace,
as designed; only an explicit reviewed physical response categorizes the
Jolt and garment contact rows that differ. It does not bypass the prior
strict native physical/sole+orbit verifier. All other trace kinds remain
exact; all native frame hashes independently verified.

## Actual native result

- V2 Move `4b726fb6971bd463585fc131b5003bf6c5eae3abca92ddb4cb913e501fca175a`
- V2 Project `53ea086e5318d7ea222ce3b14ea6e939e3ae2a4d12a9a26ff99d30965213cf68`
- Actual V2 log `22ccecd8ea6c7cfc7c5fa48bb0f8e916acf356e4c1d56394457ac67e0392eded`
- Actual V2 mono raw `286d3685960b1f023773e222dbf26544a17b652d1dea651f7e637ee1236f26fb`
- Actual V2 stereo raw `dd81704e07d2e8d12fe9cc89652d94fad4580992d87f9b754153ea77706c0fc8`
- Actual strict native physical/orbit receipt `76464e354a745c2ffbb676e6f369566111d5ca57e7c2da03035a168ec3850277`
- Final explicit actual V2 paired comparison `0bdcd20f73bb4535404e1c5610b7326c079a1a493e71b404dcd9e34eafea309a`

| Gate | Original actual | V2 actual |
| --- | ---: | ---: |
| Logical / cloth ticks | 168 / 336 | 168 / 336 |
| Pin error | 0 | 0 |
| Cage strain | 0.118524373 | 0.11852473 |
| Mapped strain | 0.168686748 | 0.168686509 |
| Minimum capsule clearance m | 0.00399182364 | 0.003991846 |
| Maximum initial contact pairs | 176 | 176 |
| Final residual every frame | 0 | 0 |
| Physical retries | 0 | 0 |
| Left/right sole core slip mm | 2.000116 / 2.000126 | exact |
| Left/right sole edge slip mm | 10.000014 / 10.000040 | exact |

Actual original strict limits all passed unchanged, including no retries and
all final residual zero. `Sole`, `Gait`, `Support`, `StreetCamera`,
`StreetExpression` (168 rows) and `SupportSolve` (336 rows) are byte-identical
to the original. Actual `StreetJoltCloth` differs in 156/168 rows and
`StreetGarmentContact` in 10/168 rows. These are disclosed, not passed
off as exact historical physical traces. The numeric shift is extremely
small and satisfies the original hard gates. Actual continuous 385.027605°
camera orbit, 77 held-pose camera updates, 12 mono +24 independent-eye
images passed.

## Actual visible full-cycle comparison

Every 12/12 captured native mono frame now differs from both original and
V1. Critically previously byte-identical front/oblique/rear samples 40,
49, and 82 now actually change. Changed pixel count includes shadow and
other raster effects, not a quality score.

| Frame | Exposed gait phase | Pixels vs original | Pixels vs V1 |
| --- | ---: | ---: | ---: |
| 26 | .350 | 30710 | 29183 |
| 40 | .725 | 30643 | 30643 |
| 49 | .850 | 33199 | 33199 |
| 60 | .225 | 24025 | 24339 |
| 71 | .475 | 29492 | 29481 |
| 82 | .725 | 25155 | 25155 |
| 93 | .975 | 31518 | 31443 |
| 105 | .350 | 27066 | 25712 |
| 118 | .600 | 32324 | 32398 |
| 140 | .225 | 28638 | 29678 |
| 155 | .300 stop blend | 16777 | 17582 |
| 167 | .300 stop blend | 9809 | 10103 |

Actual private same-frame triples (original, V1, V2) establish a substantial
visible upper-body pose improvement across both half-cycles: front 40 has
opposite arms moving, rear 82 arms bend closer to torso rather than spread
in an A-pose, profiles 60/105 show purposeful opposing bent-arm reach and
forward torso lean. The visual result is still not an anime run acceptance:
the fingertips/flat palms remain horizontally stretched at forward reach;
wrist alignment and compact hand curvature are weak, shoulders/upper arm
silhouette still blocky, and the protected original lower-body pose reads
like a trot/walk. Next deliberate art should target compact relaxed
semi-curled hands, neutral wrist curves, elbow drive close to the ribcage,
and a separate reviewed lower-body key-pose/launch/landing design with its
own original hard support and cloth gate. No private source/captures or
user reference images are included.
