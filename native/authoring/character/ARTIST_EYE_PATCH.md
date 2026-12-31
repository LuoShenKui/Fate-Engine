# Artist-authored eye surface patch review (opt-in)

The original Fate Face Retopology module marks real anatomical edges and audits the whole face; the original Eyelid Review checks Blink pairs against a separately authored closed collision proxy. Neither generates or reviews two independent front eye surface layers. This companion reuses the existing ordered edge-cycle and canonical witness functions. No auto eye, sphere, oval, head, eyelash, brow or character is created. It is an explicit neutral source reviewer for the new artist workflow, not a replacement for the existing face-topology, collision, expression or native gates.

## Artist workflow

Register `fate_artist_eye_patch.py` explicitly from the same folder as the canonical `fate_face_retopology_workbench.py`; existing package defaults are unchanged. In the **Fate Retopo > Fate Artist Eye Patches (opt-in)** panel select actual separately modeled sclera and iris disk meshes with independent UV0 charts and materials. Use ordinary Blender modeling and UV editing.

- Each disk has an artist-defined actual curved outer rim and 1–7 additional closed interior edge rows, with equal 4–64 corner counts, actual quad strips linking adjacent rows and an actual central triangle fan. This narrow tool reviews radial disk topology; it refuses loose surfaces, missing loops, inferred row correspondence and other topology. In Edge Select Edit Mode, select each cycle and mark numbered row 0 (outer rim), 1, etc. The exact edge markers are `FATE_EYE_PATCH_ROW_000`, etc. Correspondence is verified against real quad edges. The tool does not reconstruct geometry from a portrait or from old mesh indices.
- Each actual patch's active rendered UV0 is verified from its existing loop UVs: positive triangles, within unit square, no overlapping triangle interiors. The tool does not create or alter UVs. Distinct material ownership is required. The sclera must have an opaque actual shader; the iris may be opaque or BLEND with a real, packed RGBA image, direct color and alpha sockets from the same texture, actual nonconstant alpha and explicit active UV0. The tag operator sets only `FateEyePatchLayer` and `FateEyePatchAlpha` metadata, never changes the material graph. Direct Principled surface only; unsupported shader mixes, transmission, unreviewed UV sampling, implicit shared material and alpha claims are refused.
- Choose an explicit artist-authored static Empty per eye: local +Z outward from eye, +X across eye and +Y the other eye-plane axis. This frame is orthonormal, no reflection. Choose minimum and maximum separation in metres. Actual triangles from each patch are projected in that frame and must be consistently oriented, nonfolding and nonoverlapping in area. The iris footprint must be fully supported by the actual sclera. Exact affine depth differences are evaluated at vertices of every covered projected triangle-intersection polygon; checking only original source vertices can miss a crossing between triangulations. This is neutral graph-surface separation, not a guarantee of intended silhouette/appearance outside this view.
- Review and optionally write a new JSON draft receipt. Existing source geometry, material graph and UVs are not modified by review or export. Any new actual artist geometry/UV/material revision obtains a new digest. This source-only witness does not assert the whole shader graph, artist acceptance, native EyeSurface overlay admission, collision globe, eyelid coverage, oblique appearance, rig, expressions, or production signature. An artist can paint graphic highlights in the independent actual iris image; separate geometric highlight overlay admission is not part of this initial two-layer gate.

The fixture uses synthetic original curved disk rows and an original tiny RGBA texture. No VRoid, Shino, third-party art, user reference pixels or actual character data are used. Two synthetic materials separately prove actual opaque and actual texture-alpha BLEND ownership. The actual Blender positive/negative and independent cold-open test is reproducible in a fresh folder. See the source-only receipt.

## Actual synthetic source proof

Blender 4.3.2 create and independent cold reopen both exited 0. Actual mark-row, tag-material, review and JSON-export operators ran; the canonical retopology module stayed registered after the opt-in module was unregistered. The two explicit synthetic disks each have 17 vertices, 24 triangulated faces, 8 outer rim edges and two artist rows; no projected or UV interior overlaps. Actual 74 projected intersection polygons covered the iris footprint (8.2600e-5 m²) with minimum/maximum depth separation 1.20986/1.81714 mm, inside the explicit 0.5–4.0 mm bound. The separate actual iris OPAQUE variant passed; the saved BLEND material owns an original packed 4×4 sRGB RGBA source with actual alpha min 0 and max 1 and exact color/alpha binding. All 13 malformed source examples were rejected; a valid changed iris position yields a new digest, restoration reproduces the old witness. Cold reopened saved .blend replays exact review; no source file mutation.

From repository root, use a fresh directory:

```sh
D="$PWD/native/authoring/character"
OUT=/tmp/fate-artist-eye-patch-proof-fresh
blender --background --factory-startup --disable-autoexec -t 1 --python-exit-code 2 \
  --python "$D/test_artist_eye_patch.py" -- "$D" "$D" create "$OUT"
blender --background --factory-startup --disable-autoexec -t 1 --python-exit-code 2 \
  --python "$D/test_artist_eye_patch.py" -- "$D" "$D" cold "$OUT"
```

No actual character geometry or visual acceptance was evaluated by this source test.
