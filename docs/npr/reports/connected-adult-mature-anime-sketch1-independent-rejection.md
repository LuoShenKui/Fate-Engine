# Independent connected adult study: rejected first mature-anime morph

## Evidence and decision

The independent reviewer inspected all eight actual matched 720 × 720 Blender Workbench neutral views (front, quarter, profile, rear, same camera per pair) and both actual half-strength front/profile views. SHA-256 of each on-disk image matched its recorded receipt; per-view camera matrices and orthographic scale were exact across baseline, full, and available half. Same smooth shading, cavity disabled, Catmull-Clark level 1; this does not compare different subdivision levels. No new render, private reference pixels, or mesh files are included here. This candidate is an experimental derivative of the licensed CC0 connected adult base, not Fate production art.

- Licensed neutral derivative input: 9256a765894e672abb512ed3bceba796b64af56c9def1989691e71a5730ec142.
- Upstream receipt: 42f945ea455fc66d533bbd4d4548122d860aab18bada91ab828f097c76a938f3.
- Exact candidate source: 9c6730ebecf95dbf7e6f25f74cdc23a2cf7bc0fea4e05f189e906d5c0c2ac220.
- Authoring source script: 84eaec1efcf37fa38a451e303187795f8c512e88157e23448cfa85493fccd7a6.
- Actual geometry receipt: ac559107cb4b7496120d961189275a6c9b8eaf56b9934bf8d112aaec33a26966.
- Full matched rendered receipt: 447bc66942adc9674b497cf556a0a93aee3db5e1e9611499203c3d22d0c7c424.
- Half diagnostic rendered receipt: 3faf9398e622e472c4431c958227988af875018c6f26e94edccc30bd96e1c3a8.
- **STOP full and half.** No native binding, visual acceptance, or runtime/product approval. The source receipt confirms an unchanged licensed input. Keep the rejected workfile rather than promoting or silently replacing it.

## Visual reading (same matched clay, not numeric beauty scores)

| View | Full morph observation relative to neutral source |
|---|---|
| Front | Distinct closed rings around both sockets read as goggles; large circular eye openings and exposed globe replace the natural lid-to-cheek transition. Upper orbital bulges and lower rim grooves dominate the face; mouth and slight chin taper cannot restore a coherent mature anime likeness. |
| Quarter | Especially clear raised circular patch wrapping the outer orbit, with sharp lower rim and abrupt inner corner/nose crease. The source cheekbone-to-temple surface is no longer continuous in appearance. |
| Profile | Orbital rim projects as a separate raised circular plane; upper cheek has an abrupt groove and lid shape does not read as almond. Nose projection is reduced, but its transition into the mouth remains realistic and shows locally stepped contours. The actual neck/chin continuity is retained. |
| Rear | Nearly unchanged broad connected skull/nape and shoulder silhouette. No new obvious rear join; this proves only that a localized front edit did not destroy visible posterior shape. |
| Half, front/profile only | Hard full-strength ring becomes a swollen lower eyelid and exaggerated brow bowl; the opening remains circular and the profile still reads as largely realistic but locally dented. This is not a useful visual compromise or evidence of quarter/rear quality. |

Existing neutral shoulder shading patch remains visible in the matched front/quarter; this is inherited and not evidence of a new morph crack. Inspect underlying normals/stock evaluated geometry separately. Absence of hair, eyebrows/ink, clothes and NPR in this clay is intentional; they should not be used to conceal the ring.

## Measured technical rejection (authoring receipt, not native)

| Strength | Raw low-area / reversed / new nonadjacent body pairs | Evaluated level-1 low-area / reversed / new body pairs | Evaluated eye/body added pairs L/R |
|---|---:|---:|---:|
| 0.0 | 0 / 0 / 0 | 0 / 0 / 0 | 0 / 0 |
| 0.5 | 0 / 0 / 0 | 0 / 0 / 0 | 1 / 0 |
| 1.0 | 2 / 52 / 18 | 22 / 91 / 24 | 2 / 0 |

Baseline already reports 108 raw / 83 evaluated body self-pairs. Their expected contact ownership is not established by this report; unchanged pair count is not equivalent to strict self-contact clearance. Full evaluated minimum area ratio 0.028684 and signed rest-normal dot −0.976603 are outright technical rejection; half has one new evaluated eye/body pair despite no raw body failure. Thus neither is a clean accepted test. No threshold changes.

## Next geometry direction (engineering hypothesis to test, not verified fix)

The authoring code applies an anisotropic affine eye expansion (1.33 width, 1.42 height) to a compact radial support, with the weight changing across 0.88–1.33 normalized radius (10.8 mm in the lateral/vertical dimensions at 24 mm support radius). The large displacement relative to this narrow blend interval can compress/fold neighboring brow and cheek surface. The same complement 1-w suppresses nose/lip/jaw transitions in the orbital support. The visible rings and actual inversion are consistent with this construction. Do not simply scale the rejected key down, expand the eyeball alone, or add lighting/ink to hide it.

Use actual eyelid and canthus edge-loop ownership, coherent upper/lower lid and corner placement, preserve coverage across the globe at neutral and blink, and use broader connected geodesic/Laplacian displacement support into brow, temple and cheek rather than radial patches. Lower lid to cheek and brow to temple must flow without an enclosing ring; retain full connected head/neck/jaw and anatomically sensible side nose-to-lip contour. Preserve unchanged source and independently editable candidate. Evaluate raw and subdivided 0/.5/1 including contact ownership, inversion, low-area, lid coverage and actual full four views; a numerical pass without coherent front/quarter/side planes is STOP. An art GO here still would not be native admission.

## Verified actual image digests

| Variant | View | SHA-256 |
|---|---|---|
| same-base | front | 26898572847cdea0c09ef0b8ea425ed01d41b6802e953ade6fa852061044bb97 |
| anime-sketch | front | 9ef10453698018e75b3f1f2cf1a66d41259a8c0ba1fc3188e651c57647a96877 |
| same-base | quarter | e3936fe143bfde1b41a90fe03ca75355cc4bf5b522d39954ef509b29a10d441d |
| anime-sketch | quarter | cb681a67d5424a30ead11d964ddbaec8365efe0ac17d0139dc8cabaeef884672 |
| same-base | profile | c523dad1e27cb27d6a5ce12c788fa5ef234c9176236bc3fe2e3655d1f78668df |
| anime-sketch | profile | 34d71f9ada2d8b9c4651ede84637a9952e2b8dcfbcfaf72e9475d5262b4d05f0 |
| same-base | rear | 1cdbba42f71b7befb2c3aefba7502208314cd62fb1904803effb9ff5a2456003 |
| anime-sketch | rear | f5296eef0643a051886114b8952877d3d311f5ff7d50aecc6f67910edce6903f |
| half-rejected-diagnostic | front | 2d99385f837ffc12703a9cef3512d69a2394a0e05a46eb80deb12246e6e15126 |
| half-rejected-diagnostic | profile | 30970fa7dc2993603ffa5181882e99bc36ef6d6af4e85eb8985907f05a8cad6f |
