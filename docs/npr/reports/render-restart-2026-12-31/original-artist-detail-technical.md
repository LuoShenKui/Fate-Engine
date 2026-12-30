# Original F02 artist detail: explicit material eligibility and technical control
Status: unsigned source diagnostic / source test only; actual renderer gate pending.
Neither reference art nor original face/hair silhouette receives artistic approval.

## Actual observed baseline (immutable 25fe06a, Linux software Vulkan)
The existing isolated-stage reviewer completed actual Classic 6 active/6 observed
(stage-view pairs; actor outline and independent actor key), six other stage IDs
inactive, 15 PNGs, with exact A restore and unchanged source closure. Log SHA256
a5eb9616ac061fd17474c3cf6abef77c53600859bc66ca80d4f2f862da645b1a.
Bishoujo CTest completed 11.53s, 15 active/8 observed/7 configured-unobserved;
linear and independently decoded PNG evidence observed actor outline,
face detail and independent actor key. The original F02's eye/hair features
did not visibly respond simply because enabled in the Fidelity profile.

Original signed F02 material profile
6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f
and runtime GLB
2a9d1838b8269bb9aa8ef33181e9fa2e9188e13033ddbe27732466512bde94b2
contain:

* `Fate_Eye_Surface`: opaque textured bilateral geometry, no authored
  catchlight. The existing native loader explicitly requires a textured
  blended Eye overlay, so F02 is ineligible; do not silently change alpha,
  create an overlay or bypass the loader.
* `Fate_Hair_Base`: opaque textured actual wrap and fringe share this
  one slot and atlas, with no `hair_band`. Both actual UV0 owners verified.
  Independent texel-center audit by the asset and character teams finds
  over 99.9% of the fringe atlas already occupied by wrap. This explicit
  common-atlas guide is intentionally shared; it does not provide independent
  lock authoring. Future artist approval must explicitly choose shared paint
  ownership or separately reviewed UV/material revision.

## Actual source diagnostic
The offline generator refuses any GLB other than the above exact original
F02, verifies unique HairBase owner and opaque source texture contract,
checks both actual UV/index streams, and paints two declared tapered common
UV0 strokes into an unsigned 256-square linear grayscale PNG. No reference
pixels, old topology index inference, signed material edits, or GLB mutation.
Actual source execution and independent reexecution both produced exactly:
guide SHA256 497701426495d9e5348983c096e1efc1c7c19450d6c9eff34afde00f66fcd422;
receipt SHA256 1fe9ccbe4b61850930ef497ee8abab917882c55a1d421a7046975694c1491f14.
Wrong source rejected on exact digest before output creation. Actual guide
has 6015 nonzero texels and includes 234/3938 wrap UV vertices and 75/1252
fringe UV vertices above mid intensity. UV/index witness digests respectively
f1b80c8347b58e705cc9a8aea61e0a61dafbdfb0a785ad95978d8bbc0995d039 and
6ad8946736b6aa4be9df5dc848009d6f8667b2f078f4117ca55d66e23a37f57f.
No map or reference pixels are included in the repository.

## Optional actual renderer gate
`fate_native_vulkan_artist_detail_technical` (CMake optional explicit
F02 project, tagged compatibility project, unsigned guide file). The signed
F02 is read through the actual loader; the guide is used only in a separate
in-memory CharacterMaterial/texture data copy of that exact original asset.
Hair band .69/.16/.04/.55 with linear .24/.16/.12 tint and view response 0
exercises the existing shader, not a new shader. All unrelated source data stay
unchanged. Three frozen front/oblique/rear cameras compare exact disabled
source, A/B/A restored readback, shadow counters and actor-outline control.
Independent black/white visible target material support records changed RGB
and final alpha, requires zero change outside that support and zero overlap
with the independent actor-outline removal, and exact hair alpha.

The separate existing signed tagged compatibility fixture owns actual
`F00_000_00_EyeHighlight_00_EYE`, textured Blend Eye with catchlight .85.
It is used only for eligible Eye renderer behavior, not as a Fate-native
character or design approval. Unlike hair, the existing shader's catchlight
intentionally affects local overlay alpha; measure final alpha and restrict
any changed RGB/alpha to visible target support. Exact A restore and unrelated
world/body/outline, source state and shadow controls are required. The original
F02 opaque Eye remains explicitly unavailable. Current graphics test source
is uncompiled/unexecuted; no visual or native product admission claim.

Future first-author HairBase/eye data transaction must have explicit material
and UV ownership and source approval; neither this diagnostic guide nor the
compatibility overlay authorizes signing an F02 revision.

## Exact integrated 276 result and oracle correction (not aggregate PASS)
At e7ec88771c609fa7afbbc27c12981d31f5136305, actual Linux Vulkan test142
failed in 11.69s at eligible Eye mask containment; retain this result:

| Feature/view | Visible old support | Changed RGB | Changed final alpha | Outside support | Outline overlap |
|---|---:|---:|---:|---:|---:|
| Original F02 Hair frontal | 10172 | 722 | 0 | 0 | 0 |
| Original F02 Hair oblique | 11941 | 1132 | 0 | 0 | 0 |
| Original F02 Hair rear | 25342 | 2979 | 0 | 0 | 0 |
| Eligible compatibility Eye left | 12 | 19 | 0 | 7 | 0 |
| Eligible compatibility Eye right | 14 | 21 | 0 | 7 | 0 |

All source-disabled and restored pixel arrays exact. The original Hair
technical positive passes independently, but the Eye support gate did not.
The previous mask compared dark source-texture black/white RGB only with the
feature off. It cannot represent the existing shader's deliberate alpha
response or reliably identify dim quantized RGB. Correct the independent
oracle by decoding the exact signed overlay texture, preserving every alpha
byte and replacing RGB only with white. Re-encode/re-decode and require exact
RGBA witness, clone sampler/image binding to the selected slot only. Render
independent black/white extremes with actual source alpha and actual authored
alpha response off/on, compare each to separate same-geometry zero-opacity
overlay; preserve native depth, stencil, occlusion, camera, pose and blending.
No dilation or union with actual feature-under-test pixels; all changed source
RGB/alpha pixels must be in this independent support, with zero outline overlap
and exact source/restored buffers. Retain the earlier exact mask as an
independent measurement, separately report new support and changed pixels
explainable only by alpha-response support. This is a test-oracle change,
not a renderer/material behavior or acceptance threshold change. Its actual
compile/renderer evidence is still pending; until then Eye remains failed.
