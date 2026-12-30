# Full original B05/B25 head expression v3 technical-art bridge

This is an authentic **full original** 2,502-vertex head and 50-vertex
mouth-line diagnostic, not a six-vertex mock, not a new engine, not
copied/reconstructed unrelated art. It retains the original B05 49
neutral mesh streams, original binary prefix, existing identity target
catalog/deltas, original material roles and 38-bone rest/inverse palette.
The old B25 baked head is not substituted for the B05 editable head.

## Original expression provenance

- B05 original independently authored source GLB SHA
  `06c52a3e2d1ead930b97fb41c3508bb45aa5d24d10f0a0e600b3bf9a8ab74c76`
  contains actual iris, ink, full face and static identity targets,
  but **no blink or smile targets**. The historical original B25
  physical asset SHA
  `f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d88312bd5d15d785422f1`
  contains eight real existing original **native-generated v2 blink**
  target streams (four iris covers, four lid ink strokes), not smile.
  That generated historical representation is not falsely described as
  new artist hand-sculpted eyelids.
- The old B25 head overall differs by up to 5.94 mm from B05.
  Reuse is limited to exact historical iris/ink/cover meshes and morphs
  only after proving that the 38 joint names, rest hierarchy and inverse
  palette, both iris and all four ink POSITION/NORMAL/UV/index/skin
  streams and canonical material names agree exactly. Additionally
  the 68 source head vertices in the spatial iris-adjacent region have
  exact neutral positions and matching head topology/UV against B25.
  No compatible source is inferred from the unrelated recovered art
  study, and no legacy vertex number remapping is fabricated.
- Smile is a **new editable original B05 Blender shape authoring
  diagnostic**: a bounded, artist-inspectable spatial corner lift,
  modest widening and cheek lift on the actual original 2502-vertex
  skin and actual 50-vertex mouth-line geometry. Both receive the same
  smooth local displacement so the graphic ribbon follows the face.
  This is a first authored expression shape proof, not beauty or
  user likeness approval. Blender exports the actual position-only
  sparse keys; migration copies their actual indices/values unchanged.

## Reproduce (owner-private files)

1. Run Blender against the actual archived/regenerated B05 editable
   source and exact original B05 GLB:

```sh
blender -b PRIVATE_B05.blend --disable-autoexec --python-exit-code 2 \
  --python native/authoring/character/author_original_full_head_smile.py \
  -- PRIVATE_B05.glb NEW_SMILE_DRAFT
```

The original neutral mesh streams and prior identity deltas are checked
against the unedited B05 GLB. The draft contains the actual editable
`smile-source.blend`, `smile-source.glb` and digest receipt. A partial
or failed draft lacking its receipt is invalid.

2. Migrate only the exact historical blink and actual Blender smile:

```sh
python3 native/authoring/character/migrate_original_full_head_expressions.py \
  PRIVATE_B05.glb PRIVATE_B25_HISTORICAL.glb NEW_SMILE_DRAFT NEW_FULL_V3
python3 native/authoring/character/verify_original_full_head_contact.py \
  NEW_FULL_V3/character.glb NEW_APERTURE_RECEIPT.json
```

The original B05 BIN is retained; only the 10 actual dynamic targets,
4 original cover meshes/children and explicit version 3 semantic
metadata are appended via the existing expression binder. Native
preflight and owner stream checks apply unchanged. Wrong original
B05 or historical B25 hash, wrong smile receipt, independently rehashed
changed neutral POSITION and changed static identity delta all reject.

3. Use the actual original physical template recovery and existing
   `stage_original_dcc_physical_source.py` with the new v3 bridge receipt.
   Review and Cook using `fate_native_dcc_reviewed_cook` with an explicit
   digest and fresh private output. An independent native proof compares
   actual B25 legacy vs v3 blink at five weights and all actual 12
   mixed v3 blink/smile states before and after native physical Cook.
   No new signer or alternative engine is created.
4. To inspect actual geometry using Blender (not Fate NPR), run
   `review_original_full_head_expressions.py` against the new full v3
   GLB. It imports actual shape keys, tests affected mixed triangle
   orientation, writes a private editable review blend and renders
   neutral, half-blink, closed, and smile in matching diagnostic
   cameras. Run the same tool with `--legacy` against the original B25
   GLB for visual comparison of historical neutral/half/closed blink.

The optional existing exact B25/N130 private archive regression invokes
`native_original_full_head_expression_test.py` (and its new native
probe target) without rerendering all diagnostic views. It regenerates
the editable original smile from B05 source, performs source/mutation
tests, authentic legacy migration, aperture proof, native Project
review/Cook and exact sampled native expression comparison.

## Actual technical proof (not accepted art)

The full v3 actual source GLB SHA
`b245adb770f17047e72b66af1ad2c122a69da2e6cfd36c6b6d37007b954ad8f4`
contains 53 meshes, 10 v3 expression binds, 18,173 total vertices,
22,626 triangles, 18 materials and 6 original embedded images.
Original B05 neutral streams and static identity deltas remained
exact. 206 actual head vertices and 50 actual mouth-line vertices move
in the new smile, maximum 4.362mm; at five Blender mouth-contact
weights no new face/ribbon crossing and only 0.0434mm maximum increase
in nearest surface distance. The minimum positive ribbon clearance
remains about 0.972mm. Across 9 blink weights, actual original iris
projected cover grew monotonically 10% → 100% in both eyes, 37,152
actual triangle depth samples, minimum depth clearance 0.559mm, no
projected triangle reversal. Native v3 structural guard unchanged.

Actual native loader and original physical Project Cook/cold load
passed: cooked GLB SHA
`dacbd8009ced13dd5030b66231ea16d90da0b7a93de0f9e84a71343cb97a31f8`,
46-file signed consumed closure
`9267c2d301ecd9002409e37812968d746d030205457c898cc899a7eeb7551c37`.
The path-based Project descriptor SHA can match earlier diagnostic
packages even when the actual asset differs; use the exact consumed
GLB and complete closure hashes. Independent compiled native comparison
passed 4,480 historical-v2 vs v3 vertex samples exactly and 41,376
actual mixed expression vertex samples exactly before/after Cook,
including 8,604 displaced samples. The full head is not a mock.
The initial actual imported Blender proof sampled 15 mixed states
with minimum affected orientation ratio 0.6790, zero reversal.
All five adversarial mutated inputs rejected. The owner-private raw
assets, Blender review files and renders are not uploaded or committed.
These are technical-art pipeline/geometry acceptance evidence only;
native runtime presentation, final appearance, other expressions and
product art acceptance remain separate.

## Actual same-camera visual diagnostic and seven-piece composition

Corrected diagnostic exposure produced ten actual Blender views: neutral,
closed and smile at 0/45/90 degrees plus half-blink front. Historical B25
v2 re-rendered in the exact same camera/lights (seven views, four Cycles
samples vs sixteen on the full head; not pixel-equality). Visual inspection
confirms progressive half-eye closure and fully occluded front/oblique iris
in both historical and migrated original geometry. A faint closed lid
perimeter remains, as on the historical original. The new smile lifts
actual mouth corners but becomes rather V-shaped at oblique angles; the
old original stylized face/hair remains an **unaccepted art diagnostic**.
No post-render filtering or 2D generated image is used. Actual review
receipts: full v3
`ff2952b0daec27bcb28c118e4f0665c2ab0d16b0524ef384f787079a9a50b424`,
legacy
`37028ceb348c2bc3a96fd7ae8a0f749e43feef805448d710b6615da846e52130`.
Private contact sheets SHA full 3x3
`ac399be6d36c7387a9ad54cf9314c021015233f28750bc6c413a5663e892e9d9`
and actual historical/full blink progression
`8004ae3de54b838cf5446a9556d014c3220e181833c35a87b12671c963416ed4`.
The strict actual 9-state aperture contact receipt SHA
`b1371c86749b1092dee78d2be01bc823cd9cd99665d2ee45f0a3399b2fd4e3b9`:
measured minimum clearance 0.559135mm vs unchanged guard minimum
0.248mm (original 0.25mm with float tolerance).

A separate actual composition used the existing exact original B05
seven-piece support delta from independently verified fit receipt
`d231398af3eb8eecc8b0010701f651b96758cd43ed9db8d8c7daad0377f6b4c8`,
corrected GLB `0e558d86b370ca0ccd24c6134d7b1ef6d20b6da5e738c7ccdc0ea853ee8c71a5`.
It changed exactly two collar and five bow accessory streams, no head,
hair, identity or other material/geometry. The actual existing guarded
transfer verified original binary/metadata/accessors, v3 expression,
rest and projected accessory triangle corners exact. Composition GLB
`76189e9dd3946086fcbb5f08560ae96ac73e2e7e5e38c606e96219eb7dabdf64`,
receipt `4d99ee4ed8a2cf54e2e5de46e20dbd62c29b5902f402768775b7af3c885a23b3`,
original native physical Cook and scoped cold reload produced
GLB `055c9a3fcdebe7195200efe130a7f3542d295f1c1e8caddd849205ff2d5ea776`,
46-file closure `9c4c541d64b21b3731ef3151eb0724975eeadd41e67cc053e69078244d8c4dbe`.
The independent native comparison requires all 42 original remaining
neutral mesh streams exactly and 7 exact separately loaded corrected
source streams (not a skip), retaining 4,480 historical and 41,376 mixed
native expression samples exactly. Probe log SHA
`5d60f1d9f0f3bb36e493bca0fd3ccdbd2dcd8a7ca91a1dc44bc14f4eec70d61a`.
The actual original native headless Jolt functional gate passed separately
on the full-head and full-head+apparel packages, each 168/336 ticks,
34 publications, pin/residual zero, cage .143319249 and mapped .158361077;
the two lower-body functional CSV traces happened to be byte-exact
`75c2134c3ea541acae9e8b54642018cbffb7d19546ae0c8a4af05951fb5e2e12`.
That does not imply identical collar/bow art or full rendered output.

To replay optional composed proof, pass the previously reviewed corrected
support directory and optional actual native physical headless executable
as trailing arguments to `native_original_full_head_expression_test.py`.
This keeps all private asset provenance explicit and uses only the existing
transfer and reviewed Cook. No new hair, no new head approval.
