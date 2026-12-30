# Recovered original B25 character native regression: original versus independent mock

The same exact pinned 3842708d room binary used in the independent-head
technical composition proof was rerun with the recovered actual original B25
standard head, body, hair and authored motion. This is a separate original
variant; it is not the synthetic head mock and is not an artist-approved final
character. No private art or capture is included.

Use the command and strict verifier documented in
[original-runtime-orbit-closure.md](original-runtime-orbit-closure.md), pointing
at the locally restored original signed physical Project, without changing
that descriptor or its original character asset. Then compare the new original
and previous neutral/mock physical records against their exact historical B09
accepted receipts:

```bash
python3 native/authoring/character/verify_original_runtime_recovery_pair.py \
  historical-physical-proof.json historical-neutral-physical-proof.json \
  recovered-original-runtime-receipt.json independent-neutral-runtime-receipt.json \
  recovered-original-runtime.log independent-neutral-runtime.log pair-receipt.json
```

Historical source is the authorized B09 physical proof archive; its
`physical-proof.json` and `wide-physical-proof.json` are byte-identical.
This compare reuses the unchanged strict original physical verifier on each
runtime trace and requires exact equality to each variant's own historical
numerical receipt. It also requires byte-identical gameplay/pose support/camera
traces between the two current runs. It does not require geometrically
different cloth assets to produce the same cage topology or physical trajectory.

## Exact original native result

| Metric | Recovered B25 original | Independent neutral mock |
| --- | ---: | ---: |
| Logical / physical frames | 168 / 336 | 168 / 336 |
| Max pin error | 0 | 0 |
| Cage strain | 0.118524373 | 0.143327534 |
| Mapped strain | 0.168686748 | 0.158362031 |
| Minimum capsule clearance, m | 0.00399182364 | 0.00397295132 |
| Max initial contacts | 176 | 170 |
| Final residual, every frame | 0 | 0 |
| Physical retries | 0 | 0 |
| Left/right sole core counts | 31/32 | 31/32 |
| Left/right maximum core slip, mm | 2.000116/2.000126 | 2.000116/2.000126 |
| Left/right maximum edge slip, mm | 10.000014/10.000040 | 10.000014/10.000040 |
| Continuous measured camera sweep | 385.027605° | 385.027605° |
| Held-pose camera updates | 77 | 77 |
| Actual mono / stereo images | 12 / 24 | 12 / 24 |

Current original physical statistics match the full historical B09 original
wide record exactly; the independent neutral physical statistics match the
historical B09 neutral record exactly. Actual current logs have byte-identical
`Sole`, `Gait`, `Support`, and `StreetCamera` (168 rows each), and
`SupportSolve` (336 rows). The exact physical traces differ because the input
geometry differs, as expected.

- Original cage 168 particles / 24 pinned / 288 faces / 558 edges / 408 bends.
- Independent neutral cage 168 / 24 / 288 / 567 / 408.

An additional GLB accessor audit compared the original physical template,
independent pre-cook DCC source, and resulting Cook. The skirt's 3360 indexed
triangle corners in the independent pre-cook versus resulting Cook are
position-identical (maximum displacement 0). The original B25 physical
template versus the independent DCC source has a maximum difference
0.0235979855 m. Thus the topology/cloth trace distinction is an existing
body/skirt source variant distinction, not source geometry loss during Cook.
This is not a claim that different source identities have byte-identical
physical cages.

## Scope and observed actual art gaps

The actual dynamic front (frame 40), oblique (26), profile (60 and 105),
and rear (82) captures show a complete original face and hair; unlike the
independent technical mock, there is no missing facial surface. However the
eyes remain wide, circular and staring, the short bob has triangular spikes
rather than smooth swept hair volume, and the face has angular pink shadow
patches with a faceted chin and weak nose/lip silhouette. The user reference
calls for a mature, almond-eye, softly volumetric and side-swept longer bob.
The wide capture head occupies only about 80 pixels; it is not an adequate
close-up likeness review. The upper-body running poses remain stiff and
nearly upright with splayed fingers and little visible torso/elbow action.
The garment follows real physical constraints, but a numerical collision
pass does not make these animation poses hand-drawn. Artistic acceptance,
hardware FPS and full product acceptance remain open.

## Exact receipt provenance

- Runtime: `195a3970aa02c950b7bd55cefdd2249db6703b81261dc40f14e5924fbc2903e2`
- Recovered original physical Project:
  `8f3dd444a0dd81fabb98ae482856447095bb3ec0575dbc35bd0ffd0b66752c40`
- Actual recovered original character GLB:
  `f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d88312bd5d15d785422f1`
- Historical B09 original physical proof:
  `e12c7365181c5ca952fa08a9160355f639f6a6ea6502387776b8eeb08bcdd218`
- Historical B09 neutral physical proof:
  `1fa01720abf7638eae2e343d3e01b5da6d84bb02bffd585a47edd31f400a798b`
- Actual current original native log:
  `2c075b09b69464235e20177aff83dc45a2fd2063330c5986ac3cab29cc8e3a42`
- Actual original pose raw:
  `a726e0de8b93d1264b0a6f3a6b57c80e99b508d27dc0ea65732bc6770b75c77d`
- Actual original stereo raw:
  `38ae26c34a3f32d0d2abc8028b7c8299e1cfbb276c0e7cfb074ed9d8f816ca6a`
- Current original runtime receipt:
  `7a5b513bd758ff1de5970497b2233d0deff64d11169a04df46fb1c77c6218d4c`
- Current independent neutral runtime receipt:
  `84ede2137c5df6f494ae762f9840e2b161accd5a6db8b1e8f8c6eba4e3d87f57`
- Exact paired historical verification:
  `fc9411fc18488127cbaf589af0351b9d0246f7016079ca4df6227da7ad4ec2fe`

Both actual native runs exit zero. Intentionally swapping the two historical
variant receipts is rejected by the new verifier with the exact mismatch
error and no accepted output. The recovered original descriptor/GLB hashes
remain unchanged. Actual private render data is not contained in this repo.
