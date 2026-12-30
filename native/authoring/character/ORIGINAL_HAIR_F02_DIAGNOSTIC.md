# F02 separate technical fringe composition on existing L04/V03

F02 artist source improved the front silhouette in actual same-camera review,
but remains **not art accepted**. The prior L04/V03 original signed private
diagnostic and every old default asset remain unchanged. F02 is a separate
explicit technical diagnostic only. No production signing.

## Exact source and native Cook

`review_original_hair_f02_composition.py review` uses previously reviewed
L04/V03 composition directory, exact independently authored L04 source
GLB, new F02 study and exact source contact/UV/root-map receipts. It
verifies exact seven retired fringe streams, all unchanged F02 source
streams, L04 wrap, original V03 collision geometry, named original
rig and inverse bind palette, actual Head-rigid new fringe skin,
same canonical HairBase material/image/sampler and true source UV0
vertex/triangle correspondence. Reuses the same explicit semantic
compaction algorithm from L04: retire old meshes/nodes, remap scene and
skin graph, no orphan mesh or old numeric owner references. All 32 retained
meshes, v3 expression extension, original textures and original BIN prefix
unchanged. Result 39→33 meshes, 78→72 nodes; new fringe 1,252 vertices,
2,496 oriented triangles, all source/GLB corners exact, 30 exact source and
exported root vertices. Original separate L04 source remains exact.

```sh
python3 native/authoring/character/review_original_hair_f02_composition.py review \
 --bound L04_COMPOSED_SOURCE --bound-receipt-sha256 L04_RECEIPT_SHA \
 --legacy EXACT_L04_SOURCE.glb --study F02_PRIVATE \
 --study-sha256 STUDY_SHA --contact-sha256 CONTACT_SHA --uv-sha256 UV_SHA \
 --root-sha256 ROOT_SHA --review-file NEW_REVIEW.json
```

Review generated exact digest; repeat command with `apply`, explicit
`--approve-review-sha256`, fresh `--output`; use existing DCC stage and
reviewed native Cook. This is technical permission only. Inputs remain
unchanged. Actual source GLB
140b6999c64c21911f1f9c1273d5910a364641171941ef17fd131b7f130de38d,
study receipt 17651cea493602e86c739b37605ec42349423d1bc63db7e9d3f2c3fd9d553d25,
contact receipt dae91b9df96984fd96af6d977cfb984d085f793db34aef99f382d9ae2956d3fa,
UV correspondence d1dd993b392fc29b8e1aa9241d5725e8e3b85820cc1733018d6db5909f2e508a,
root map d3c14f9c6cb57d4d7676c2c87913a921624ad44ddf80b601e641c3c59668aa2a.
Actual composed GLB fd39624dac7418be981803397d59ad64e61e3e0ab2e8e61cb8706414cd425931,
composition receipt 4b6bb180499a46b26aaf393575a901b5fd84fea377179b77f8878aa6b2fd6de2,
review approval 580caa7e54c4a2e23fc6f63bc8a1c54fc108ec712d58dfa1ef26c72d358bd633.
Actual existing Cook/cold loaded 46-dependency closure
222b4f5ff2dd5c948cef9b5c15dd1b67ba31a7ed3a2d8b2698e9980e0ee9d5aa,
cooked GLB 2a9d1838b8269bb9aa8ef33181e9fa2e9188e13033ddbe27732466512bde94b2,
Cook receipt 0ed798f25a773fd91e906e47f3284671b35e4fb58a6bb54099e12253dce6841e.

## Separate same-rest native mode

Use `fate_native_reviewed_original_move review-hair-f02-v03` /
`apply-hair-f02-v03` with exact same inputs as the previous L04 native
mode, but the reviewed technical F02 composition and its own actual Cook
receipt/closure. Existing exact original, V02/V03 and L04 routes remain
separate. Require actual native original named rest palette, no old fringe
owners, both new semantic HairBase meshes, 1,792 actual new native body
contact triangles, exact original Ozz guard and protected native leg poses.
The existing descriptor transaction independently cold loaded V1/V2:
V1 closure 991c333a7519ce8d6ff176e46eb836339732232135607f561bc385add5fb2471;
V2 closure a638303fe632cbc05c89cc7452978214406c823285eb95458304257332c31f91.
Actual original artist receipts/Move hashes unchanged. No automatic source
or production signing.

## Actual independent native contact evidence, scope separated

The existing opt-in CMake `FATE_NATIVE_BUILD_L04_HAIR_POSE_AUDIT` target
supports explicit F02 mode (prior matching L04 native Project, new F02
native Project, exact author F02 source GLB, fresh pose JSON, plus exact
prior L04 author GLB). Same C++ actual native skin and Ozz methods,
original material/outline/texture and all 32 retained semantic triangle
corners; exact 41,376 mixed-expression source/native vertex samples.
Actual baseline native dump and dual strict mapped neutral-face pure
Ozz 33 phases passed; no cross/self/lower cap pairs. F02 authored cap root
exception requires all fringe triangle vertices within 15mm of actual
30 source-mapped roots. L04 retained wrap uses its existing distinct
Head-local 50mm root-only cap policy; no F02/fringe cross-contact
exception. Actual F02 baseline root gap .571177mm ≤2.5. V03 actual
baseline body vertex sample comparison 254,298 exact, not merely
same bind pose. Final code also dumps actual native mixed face pose
samples at (blink, smile)=(1,0),(0,1),(1,1),(.5,.5) for each phase
and verifies each against both hair surfaces. Final multi-clip and
mixed contact receipt is a separate actual run; no result inferred from
the source code or baseline precheck.

```sh
fate_native_original_hair_l04_pose_dump PRIOR_L04_PROJECT F02_PROJECT F02_SOURCE.glb FRESH_POSE.json --fringe L04_SOURCE.glb
blender -b --disable-autoexec --threads 1 --python-exit-code 2 \
 --python native/authoring/character/audit_native_hair_l04_pose.py -- FRESH_POSE.json L04_ROOT_MAP.json L04_ROOT_SHA FRESH_WRAP_CONTACT.json
blender -b --disable-autoexec --threads 1 --python-exit-code 2 \
 --python native/authoring/character/audit_native_hair_l04_pose.py -- FRESH_POSE.json F02_ROOT_MAP.json F02_ROOT_SHA FRESH_FRINGE_CONTACT.json --fringe
python3 native/authoring/character/verify_hair_l04_preserved_native_body.py PRIOR_V03_NATIVE_BODY_DUMP.json FRESH_POSE.json FRESH_BODY_PRESERVATION.json
```
Original V03 body/cloth prior results remain separate; perform actual
Jolt and final submitted-pose tests before any product decision.
No final art, real hair spring simulation or hardware performance
claim.

## Final actual multi-clip contact, preservation and relocated physics

The strengthened actual native dump/BVH ran all three exact matching
original/V1/V2 projects: **99/99 Ozz phases per hair surface**, both
L04 wrap and F02 fringe under their distinct root exception policies.
Each hair surface also tested four actual native skinned mixed face
poses at every sampled phase, 396 per hair / 792 total checks,
including closed lids and smile combinations; **zero** prohibited
face/cross-mesh, self or lower cap overlaps. Original cap-root
intentional overlap only: L04 up to 495, F02 up to 162. F02 worst
root gap .571239mm, min area ratio .9995129 and min transported
orientation .99999979; L04 worst root gap 2.2610564mm, min area
.7997368 and min orientation .98333977. All existing strict hard
thresholds unchanged. Actual final native contact receipts:
| Clip | L04 wrap receipt SHA-256 | F02 fringe receipt SHA-256 |
|---|---|---|
| Original | f02cbfa7dd3da91f911d249d4f077253a404616aa5bdc32fb526d2de426840e5 | 3d0bfc0102a2e521d48804592dd38183f5a4f50f074f53de57cd34698a2ffa4c |
| V1 | a8521fd861f484560ce0fdcc735922abcd530c982b8e94959f4f24b1d481a355 | cce822effe835dd4ccba7a4ac0fe0f6efe9ce79649de98a68a4acff932baa6ff |
| V2 | 51972b07c0221bcfd0989e7506db957312b10ed8d5b2537a1ac66c6b15e2f5b0 | bebd2ccc794edc0bb69cdd3a6c26a16c4c346bdceb5fd7b39d8160ea9289b348 |

Exact existing independently evaluated V03 body samples matched
**762,894** actual native skinned position samples (254,298 per clip).
Receipt original c5ad0d7cde31fa74fd342d1ced36095d59d09d2a54c391b1d66d0738ee48321c,
V1 89cfefc9f18cc55868e736c2a6ff4852e3a9bf1e0ea0c06ba88b4532cc8ad6ca,
V2 c96ab7089db16262974d80f5fe81e01a973ef1ef3d40122fa299241a8c42ce46.

All three exact F02 native Jolt physical tests passed 168 logic/336
physics ticks, 34 held pose publications, 4.125m root, support83,
zero pin/min-clearance residual. Corresponding prior V03/L04 CPU
physical metrics unchanged: original/V1 cage .143285871, map
.157436609; V2 cage .143285275, map .157437027. Independent complete
49-file relocated private directory clone (46 consumed signed closure)
all files byte-exact inventory 4fc064be457a6ec6b8ef9f1baa4e3a02b714a9d15bc36a915075f9d75536ff1c,
actual native cold load and physical trace byte-exact
6b42e752ec08254b451883b3c52a377a214eab9c5b6e45def02d4638fe844a19;
receipt ccda7dfb7ded95c1d844fd14767de6070676e9a90d6336d8dd28a2bb992df0f7.

Actual 15 separate F02 negative rejection checks passed wrong five
receipt digests, stale approval, occupied output, wrong three old
native modes and five rehashed false semantic/visual claims; original
inputs immutable. Existing L04 12-case exact composition and native
motion negative regression replayed successfully against common
compaction and new independent F02 CLI. No default replacement,
visual approval, hair physics simulation, actual final submitted
pose contact or hardware FPS claimed.

## Actual native matched close visual review (not art approval)

Independent actual close bind-pose 360 review uses exact fully integrated
a03056e native Vulkan offscreen runtime SHA
43519fc004569aa6f01456a898dea58e0dfa73974516084db9ee2d7af541a4ce,
prior full-head+V03 cooked GLB dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9,
and fully composed F02 cooked GLB 2a9d1838b8269bb9aa8ef33181e9fa2e9188e13033ddbe27732466512bde94b2.
Not legacy B05 nor Blender preview. Both actual native
`--capture-head-360` runs exited zero with 24 frames each (eight
azimuths at 45-degree intervals × three signed Fidelity profiles).
Each capture same fixed head-relative framing, scene, material,
recipe, actor/scene lights, preset and ramp, no animation or physics
advancement. Full node pose digests differ because retired mesh
owners compact; prior exact named rig/rest proof is separate.
Compare with:
```sh
fate_native_room --capture-head-360 PRIOR_PROJECT NEW_PRIOR_DIR
fate_native_room --capture-head-360 F02_PROJECT NEW_F02_DIR
python3 native/authoring/character/review_native_hair_head360_pair.py \
 NEW_PRIOR_DIR NEW_F02_DIR PRIOR_GLB_SHA F02_GLB_SHA EXACT_RUNTIME_BINARY NEW_MATCHED_DIR
```
Matched tool verifies actual 48 PNG byte digests from native receipts,
exact same 24 shot camera/light/style metadata and scene/material,
reports actual RGB changed pixels, and composes only original rendered
captures into contact sheets. No generated or retouched face.
Native prior receipt e2c2054879d6881bcf69026f6d6ec3dcd137d72d2e249d384f01d7b08a6192ff,
F02 f690b9782c9e7f3c004302e3b486398e49b66795c27bd5461b289d7ef23c9234,
matched review 8a675a328ab11e6fcb1e196324ecac624848b456cbad766f22d9558de6014580.
All 24 views visibly changed in paired comparison, actual 22,970 to
59,205 changed RGB pixels depending style/angle. Private sheets cover
Classic Cel, Bishoujo, Volumetric Anime. The new side part and connected
shoulder-length hair mass are visually more coherent than the old
spiky disconnected strands, but the large heavy cape-like side/back
silhouette, spherical oversized eye appearance and tiny nose/lip
planes still do not approach mature hand-drawn art. **Art rejected**;
no default/production promotion, only real technical comparison.
