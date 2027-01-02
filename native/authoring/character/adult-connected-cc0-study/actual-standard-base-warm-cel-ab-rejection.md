# Actual Standard Anatomy Base v0: warm-cel A/B rejection

Private DCC material experiment on the unchanged continuous adult anatomy
Base and its original curved iris. No geometry, normal, eye pivot, UV, or
iris pigment edits; no native renderer or product admission.

## First actual refusal

The first actual run independently verified 11 unique external upper-rim
skin faces per side from the actual shared upper arc edges and distinct
inner/outer support. Original UVMap stroke rasterization produced 1,656
painted texels on R but zero on L. Zero sampled non-owner and cross-side
conflicts did not establish bilateral coverage. The implementation
mistakenly checked the minimum of dictionary entries present without
requiring the exact two side keys, and saved a unilateral private C draft.
That draft and receipt remain rejected; no bilateral ink or brow acceptance.
Any future check must explicitly require exact L/R keys and positive valid
coverage on both.

The first actual render exited 2 before producing a frame because the
installed Blender build lacks OpenImageDenoise support. Neither the
unilateral ink nor this failure was relabeled.

## Actual independent corrected A/B

The setup-only correction reopened the exact previous original-iris source
(not rejected C), reproduced the already proposed disposable warm-cel
material, omitted all ink/brows and disabled unsupported denoise in both
states. No source or candidate save. Actual one-thread CPU Cycles, 8 samples,
512-square, fixed common lights and cameras. A original Principled skin;
B actual world shading-normal dot fixed artistic direction, two broad warm
bands/narrow transition as emitted DCC surface color. This is not a physical
lighting or native engine proof. Actual geometry, UV, transforms, packed
iris bytes and eye material node links remained exact. All ten actual
matched frames completed exit 0; independently checked source frame hashes
and paired camera state.

| View | Decoded differing RGB pixels | Near-white pixels A / B (all channels >= 250) |
|---|---:|---:|
| Front | 83,000 | 52,517 / 134 |
| +45 degrees | 81,433 | 22,292 / 50 |
| +90 degrees | 78,557 | 4,056 / 10 |
| -45 degrees | 81,615 | 66,469 / 139 |
| -90 degrees | 78,530 | 45,163 / 58 |

These are actual decoded image counts, not art quality measures. Eye
material is unchanged but physical illumination and emissive skin may
interact differently.

## Visual decision

Actual matched five-angle and front crops reviewed. A is severely
overexposed with low-sample noise, invalidating it as a fair artistic
baseline. B creates broad clear two-tone skull and neck shadows, but
the clinical face becomes almost featureless: nose/mouth detail largely
lost, tiny bright eyes without expressive framing, and hard
forehead/ear normal boundary. **Reject the art result.** No C or
eyebrow/ink verification, no further render or geometry change in this
attempt. Original Base and iris file preserved. No private coordinates,
images, reference assets, or host paths included.
