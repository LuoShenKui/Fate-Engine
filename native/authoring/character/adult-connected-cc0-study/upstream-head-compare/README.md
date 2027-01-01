# Actual upstream CC0 isolated head comparison — anatomy guide only

The previous connected original Fate clay prototype failed visual review.
A mesh being connected, manifold or UV/rig-correct does not make it
an attractive anime character. This is an actual read-only comparison of
two distinct human-authored upstream Blender reference surfaces, not a
new Fate sculpt, source topology adoption or another procedural attempt.

**Source:** Blender Studio/community Human Base Meshes v1.4.1, CC0;
[official asset page](https://www.blender.org/download/demo-files/),
[exact public release](https://download.blender.org/demo/asset-bundles/human-base-meshes/human-base-meshes-bundle-v1.4.1.zip).
Archive SHA-256
`811f43accbb31a88266d932f8f5563b2d13586fca0ba2693aad1f5fe582b3515`,
extracted upstream blend SHA-256
`3c121505651140ceb4d69fd1d8923f7788ffadd81672f5be14845a5f2c75c137`,
same exact recovered local upstream as the prior connected female study.
Source rehashed unchanged. No VRoid/Shino geometry or user-private guide
pixels/data loaded, no workfile or derivative saved.

Actual Blender 4.3.2 background Workbench, one thread requested, six
512×512 clay images completed EXIT0. Selective append of exactly the two
original named mesh objects; no invented eyes, material pigment or
separate body parts, no geometry sculpt. Neutral studio single color,
cavity off, same camera-angle policy (front −Y, 45° and +X profile), each
source's complete head/bust bounds fitted at 1.25× largest evaluated
extent. Different original source scales/neck truncation/modifiers mean
these are qualitative relative-framing views, not pixel-aligned similarity
or numerical target-reference fit. Source object transforms retained.
Animation-realistic already has upstream Multires level1 and actually
evaluated at that level; stylized has no modifier and raw faceting.
Do not attribute their visual difference solely to smoothing or density.

| Original source object | Vertices / faces | Boundary / nonmanifold edges | Actual evaluated vertices / faces |
|---|---:|---:|---:|
| GEO-head_stylized | 4118 / 4134 (4098 quads) | 0 / 0 | 4118 / 4134 |
| GEO-head_animation_realistic | 3242 / 3234 (3206 quads) | 0 / 0 | 12950 / 12948 |

Both each one closed connected raw mesh. Both are isolated capped head/bust
objects, not a demonstrated seam to a whole body. The other verified
upstream adult realistic female connected body remains the anatomical
head/neck/shoulder/torso-continuity reference (10,582 vertices, 10,590 faces
including 10,570 quads, one closed component, separate actual bilateral
eyes, original source Multires3, explicitly nonstageable recovered
reference). See prior `CC0_REFERENCE_SCULPT_WORKSPACE.md` and
`docs/npr/reports/connected-adult-cc0-actual-independent-review.md`.

## Visual review and decision

- **Stylized: REJECT for mature anime direction.** Actual front shows
  oversized circular orbital ridges, extremely pronounced ears, projecting
  thick lips/nose and broad cartoon contour. Quarter/profile confirms
  caricature, not a gentle adult anime woman's facial balance. Faceting
  reflects raw source render with no modifier; the silhouette proportions
  remain the main issue. Not an alternative to the rejected mathematical
  face and not a sound target for copying.
- **Animation-realistic: GO only as anatomical/edge-flow construction
  guide.** Actual front/quarter/profile show a much more coherent orbital,
  cheek/nasal/lip planes, mandibular underjaw, occiput/nape into neck and
  supported bust collar contour. Still realistic, clinically small eyes,
  full lip/nose and neutral/masculine-leaning silhouette/long neck for the
  target. Does not satisfy the mature anime appearance, and isolated bust
  cannot certify a full skin attachment. No direct production adoption.

Recommend actual skilled manual stylization of an independently saved
reference-only derivative over the connected adult female scaffold,
using this animation bust only for construction/edge-flow cues. Establish
the accepted neutral shape before eye pigment, hair or material
refinement; actual front/quarter/profile review STOP remains required.
Then manually construct new Fate retopology over that reviewed surface,
with original orbital/oral/face-neck continuity, UV/normal/weights/
morph ownership and explicit new runtime admission. Retopology created
from an altered CC0 reference surface still has derivative provenance
and should be recorded as such, not described as a wholly independent
source sculpt. No Shino copying and no automated cross-section grid,
arbitrary slider or disconnected feature-surface workaround. If manual
skill cannot achieve the aesthetic, stop rather than repeat code-only
cages; use a deliberate artist workflow.

## Historical actual invocation (evidence only; not a supported runnable tool)

The exact tested source is preserved as non-executable text
`historical-source/render_compare.py.txt`; path-free receipt is beside this report.
Source SHA `c76680e885aebcdcf499475581e856e4550944c8991eb0b84fb5107dfbba30df`,
receipt SHA `e9b7c89d448dca3e3e799f5fc0045412a8f977fc40412652413dfabdcea2ee78`,
raw actual log SHA `fd35680b72a04df44abf1d54a9c0d965c9eb1e7ce63bc41344fee4d13976bd0a`.
The six individual output SHA-256, camera matrices and evaluated-source
counts are in the path-free receipt. No image pixels or raw mesh/texture
payload shipped in this report. Only licensed upstream, no external
downloads required at run time.

The historical actual run used a fresh isolated background factory
process with scripts disabled, exact source SHA and fresh external
output. The historical source refuses a loaded file, missing explicit
startup/background flags, unexpected factory object inventory,
noncanonical/changed source and occupied/symlink output before its
explicit background reset. Blender 4.3.2 reported factory startup
`is_dirty` true in related actual validation; this historical runner
instead checks default Cube/Camera/Light inventory. That is not a
complete unsaved-scene fingerprint or effective autoexec verification
under conflicting flags. Accordingly this exact source is retained only
as non-executable historical proof. **Do not execute or rename it into
a runnable tool.** Reusable future capture would need independent
hardening and actual tests. The historical command was:

```text
blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 9
  --python [historical-runner] -- [exact-upstream] [fresh-output]
```

Actual source-only capture; no art acceptance, production character,
deformation rig, native engine render or signed asset claim.
