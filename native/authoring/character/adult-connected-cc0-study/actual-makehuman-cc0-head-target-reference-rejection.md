# Actual independent CC0 MakeHuman head-target study: rejection and source selection

## Licensed source acquisition

Data-only ordinary HTTPS acquisition, no MakeHuman/MPFB application or
upstream GPL/AGPL program code executed. The official
[cartoon01 asset pack](https://static.makehumancommunity.org/assets/assetpacks/cartoon01.html)
explicitly lists the named contributed targets as CC0. Its
[official archive](https://files2.makehumancommunity.org/asset_packs/cartoon01/cartoon01_cc0.zip)
was acquired and its actual manifest/target rows inspected. SHA-256:
`5d26425ba1266218e453e2f378fc432706554180a1fd1c6d1af0a6395d8f8c29`.
The [official license](https://static.makehumancommunity.org/about/license.html)
distinguishes CC0 core graphics assets from source-code licenses; the
[creator reuse FAQ](https://static.makehumancommunity.org/mpfb/faq/build_other_chargen.html)
explicitly permits reuse of core assets in another character generator.
This study is independent reference only, not an engine or production
asset replacement.

Pinned actual [MakeHuman v1.3.0 base OBJ](https://github.com/makehumancommunity/makehuman/blob/v1.3.0/makehuman/data/3dobjs/base.obj),
SHA-256 `8e761e6624b8f54536409135d1636da63b32486a90d4897f84e121d144f6fb4c`,
has explicit CC0 and hm08 header, 19,158 vertices, 18,486 faces, 21,334 UV
records. Body group 13,380 vertices / 13,378 faces, plus distinct helpers.
The explicit adult female reference uses the same release's
[Asian female young macro](https://github.com/makehumancommunity/makehuman/blob/v1.3.0/makehuman/data/targets/macrodetails/asian-female-young.target)
SHA-256 `095fe79694fa19e1fe98d93009ec116199bd524e081c640351a10eccf2cca1eb`,
and [average muscle/weight female young macro](https://github.com/makehumancommunity/makehuman/blob/v1.3.0/makehuman/data/targets/macrodetails/universal-female-young-averagemuscle-averageweight.target)
SHA-256 `4ba5396ddabda448ece15650a566fbebfbb10239256ccb201e8f883429e12249`
(genuine zero displacement rows). Same-version
[age source](https://github.com/makehumancommunity/makehuman/blob/v1.3.0/makehuman/apps/human.py)
identifies the adult middle macro point as 25 years. This is explicitly
selected data composition, not a claim to reproduce every implicit
MakeHuman application default.

Selected `spamrakuen_anime_stylized_enhanced_head_only.target` in the
pack, author SpamRakuen, explicit CC0 and hm08, SHA-256
`44c1095f6455ca71b9bfdf7651e5d1382a07248bbb5951732e9edf1dd7e25fe6`.
Actually parsed 5,594 unique finite rows in the valid 0-based hm08 index
range, 4,410 body rows, max full body displacement 52.59 mm, actual eye
helper target rows 72/side. No changed body rows below the source head
region cutoff. The pack describes this as a head-only adaptation of
DredNicolson's target; the parent target description discusses repairing
sockets/flattening eye helpers and partial strengths for either sex.
Neither description specifies an exact starting age/ethnicity/phenotype.
Matching hm08 indices is necessary, not a guarantee of a valid result
on the explicitly chosen adult phenotype.

## Actual bounded diagnostic and stop

Actual isolated Blender 4.3.2 one-thread import from parsed source data,
with independently ordered source-index/corner-UV mapping, body and
actual eye helper geometry (helpers only, not production eyes or rig).
Initial neutral sample passed source-position and orientation checks,
with inherited BVH candidate pairs. The first actual process exited 2
at 0.35 due to a combined actual triangle/position guard. A subsequent
diagnostic invocation had a pre-open receipt-newline SyntaxError, retained;
its setup-only corrected invocation executed the exact same source and
separated polygon, UV, indexed position, and actual tessellation checks.

At target weight 0.35, actual evaluated polygon corner topology and UV
were exact for body and both eyes; maximum indexed world-position error
1.1612e-7 m (body) / 1.0788e-7 m (both helpers), within the original
3e-7 m gate. Actual body tessellation changed eight triangle identities
(four quad diagonals); helper tessellation unchanged. That representation
change explains the initial combined guard, but **does not explain away
the actual geometry failure**.

| Actual safety measure | Neutral | 0.35 |
|---|---:|---:|
| Body nonpositive orientation triangles, actual tessellation | 0 | 6 |
| Body nonpositive orientation triangles, fixed source fan | 0 | 6 |
| Body minimum normal dot, either scheme | ~1 | -0.790945 |
| Body actual BVH triangle pairs | 10 | 164 |
| Body fixed-fan BVH triangle pairs | 8 | 172 |
| New body parent-polygon pairs actual / fixed | 0 / 0 | 100 / 102 |
| L/R helper-eye BVH pairs, actual and fixed | 297 / 297 | 266 / 266 |
| New L/R triangle pair identities, actual and fixed | 0 / 0 | 171 / 170 |
| New L/R parent-polygon pairs, actual and fixed | 0 / 0 | 86 / 86 |

The body minimum area ratio is 0.144872 at 0.35 in both schemes;
zero-area triangles were absent. The helper total pair count reduction
does not establish safety; many new pair identities and parent pairs
occurred. These are conservative BVH candidate contacts, not exact
penetration depth. The six body normal reversals are independently
sufficient to reject this sample. Lower-body raw target rows remained
zero. The actual diagnostic exited 2; no full-weight sample, candidate
save, matched render, source modification, rig/native admission, or
transfer to the existing standard Base.

Retained exact local diagnostic evidence hashes (no geometry or private
source data in this report): first log
`ad932fa4a9dba8f552f8331364bb3028bc4827b1b47d6a4858628230c534eaed`;
pre-open diagnostic failure log
`6056ec1a28f55daf704b726f310aeaeefdd2da3ca7f3b79343fe507959f306c5`;
actual separated diagnostic log
`fc6e33fc4bfc0c42cb84d50f702f4f1f31c08bfbe27987f376c2885bd38d1a84`;
actual receipt
`162bae7d72ced6f9f8d2c69a87977ce947a0dda1d6b8854afafa756610d92b28`.

## Further target selection, read-only

Actual pack manifest and indexed displacement comparison, no deformation
or alternate render. Reject the child-focused `sonntag78_toonify_head`:
author explicitly says adults look strange, mentions shoulder issues,
and gives a child-oriented design. It lacks explicit hm08 header;
5,112 body vertices affected, body max 64.29 mm, 602 body rows below
the same head cutoff (max 17.38 mm). Not a lower-impact adult head.

`spamrakuen_toon_eyes_and_slim_body_head_only` is CC0 and hm08
(SHA-256 `583b29527104df32271b9d0c510a2bd80261d5ecb950acc88146bbf07edfcf8e`),
head-only adaptation of Alexander Cidbal's eye/body target. No precise
adult macro phenotype specified. Both it and the rejected target affect
the identical 4,410 body vertices. Full-strength body maximum/
95th-percentile/RMS displacement is 49.07/45.21/35.50 mm versus
52.59/47.77/38.30 mm for the rejected source. Median cosine similarity
of paired actual body displacement vectors is 0.986. This is nearly the
same broad intervention, not a genuinely distinct lower-impact trial.

`spamrakuen_sr_anime_female_head_var_01` is a smaller displacement
(body max 10.84 mm), but the manifest explicitly specifies a variation
for SR Anime Female 01/02 and removes nostrils. It changes 34 body
rows below the same head cutoff, and its required companion phenotypes
are full-body targets. Do not assume standalone standard-adult
compatibility or remove actual nasal structure. The lips target is a
companion lip shape only, not an alternate mature head.

No available alternative in this pack establishes a genuinely distinct,
lower-impact, mature adult head with verified independent starting
phenotype. Stop rather than repeat highly correlated or child-focused
targets, tune the rejected weight, or substitute a companion body.
The data license and source compatibility remain useful findings, but
there is no accepted mature artist reference or new Fate geometry.
