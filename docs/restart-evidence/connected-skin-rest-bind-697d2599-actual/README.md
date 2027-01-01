# Actual connected-skin same-rig review regression, Blender 4.3.2

Source commit `697d2599ef615627942bf0b88c356d794074084b`,
tree `fe59519ba4e758a2276df542a9bf1ce6a7d6d626`.

An isolated fresh factory background Blender 4.3.2 process used the
exact published synthetic test and read-only review companion:

```sh
blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 \
  --python native/authoring/character/test_connected_skin_rest_bind.py
```

Python bytecode generation was disabled. No owner/private/external asset
was read or written. The actual positive creates an ordinary neutral
two-bone Blender armature, constructs two synthetic connected-split GLB
streams (120 vs 117 triangles, deliberately different exported corner
row counts), and checks the same ordered named source/rest/inverse-bind
contract under the existing strict geometric split gate. This is a test
of synthetic GLB streams and actual Blender source rig inspection,
**not** a real artist split-export or cold-source CLI test.

## First actual failure, retained

The first exact source commit
`4c2e14efe6883d0f2176ca216963c025e5410ab3`,
tree `33e87b631cb85901bd91fff0203441385382ec6e`,
executed the same six test methods: **EXIT 2, five passed, one failed**.
The multiple-parent synthetic case added a child to a role mesh node,
so the existing split verifier correctly refused its noncanonical role
node before the intended new graph parent assertion. The observed actual
message was `Expected original common rig-space identity mesh node:
Fate_Test_head`, which did not match the assertion's `parents` regex.
The actual failure remains part of the evidence, not a successful run.

The corrected test-only commit adds a separate nonmesh helper carrying
the second parent edge, preserving all existing role-node metadata. This
targets the graph guard directly without weakening any earlier gate,
changing tolerance, or changing the reviewed companion.

## Corrected actual result

**EXIT 0, 6/6 test methods; unittest 0.818 s.**

- Changed synthetic topology with the same actual Blender deform bones.
- Non-LBS source modifiers and nonbone vertex group refusal.
- Stale split receipt and changed actual neutral source pose refusal.
- Same-name incorrect rest, direct parent and inverse bind refusal.
- Template palette order plus invalid template skin/mesh/frame refusal.
- Wrong candidate role transform/skin, duplicate joint, true multiple
  parent, and wrong role parent refusal.

Exact reviewed companion source SHA-256 (unchanged across both runs):
`f36582d86df334fe61ed997803818310dfabc7cad3a5bf460791968df650a8d0`.
First test source SHA-256:
`348c8bc0d4ee280177f826378db2a984fa1e9ca567871fccc82a19ec762e9751`.
Corrected test source SHA-256:
`1e60ec5ba97843a1b05c60d9f733bb62552c3a9e33785e19d8c15251cf9014fa`.
First raw actual log SHA-256 (retained separately):
`195304b42e483db2d45c61d09a82ecf3a9a0b54d072b2bab8750a77a19869a7e`.
Corrected raw actual log SHA-256:
`174f69f409c6d82ff00b1c0db9f0fca9252b65d7e03afb09fe81f73458d10ebb`.

The executed shared imports/fixture bytes were independently compared
against the corrected source commit and all eight matched:
- `native/authoring/character/fate_artist_generic_rig_handoff.py` — `f4650073d58490ee12162ac06493d9ce3d8815ef7986d9b8d17fd123253a4ad5`
- `native/authoring/character/verify_connected_skin_split.py` — `045d9082d0e5403ca810b4c7d695dbe53227d7ce905f79c56e48df9698401f89`
- `native/authoring/character/test_connected_skin_split.py` — `3c8d0147cbe66f18f5f632b60ee2712445d1f312739a823d1ea91458a5532899`
- `native/authoring/character/preflight_original_dcc_glb.py` — `3b1c70d82f571118a9ca36bc2db95cbf10c9b5a051510da73e890c5fa30313bd`
- `native/authoring/character/preflight_original_sewn_skin.py` — `965e18980bab3fe416eaa0d5d74e788d37462952e7729fd346652a9b2e80d155`
- `native/authoring/character/migrate_original_full_head_expressions.py` — `b2ba63bad142ff440b25368508ab498491e0dd93f5c07b6963cabbe293c7b6d8`
- `native/tests/native_character_morph_import_test.py` — `ada6ebac992a88847e37e08405777815d7033d86153d00294dc8dada25eaafa1`
- `native/fixtures/skinned_triangle.glb` — `08a10c713e1cf06d1df585fd555dda67587c836998af65bf359f3ad6eabfdd12`

No source file or runtime asset was modified. This result does not
authorize a product asset, verify a real artist's cold-source export,
prove exact native Cook float equality, bind identity/expressions,
rederive cloth, compile native code, or provide visual acceptance.
