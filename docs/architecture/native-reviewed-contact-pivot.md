# Reviewed rolling sole contact v1

This is an optional extension of the existing Native WalkSupport path, **not
admission of the new full-run motion**. The actual offline v03 contact
receipt reports a 0.6667-second, 1.25m cycle, stance fraction .4, six sampled
flight instants, and max observed same-vertex longitudinal stance drift
0.430mm. The existing vertical visual root curve already expresses its 17
periodic keys (-58 to -5mm); no second root transform or lateral root is
introduced.

Each side's existing `walk_support` chain can optionally replace the fixed
`contact_offset_m` with `contact_pivot`:

```json
{
  "version": 1,
  "coordinate_space": "ankle_rest_local_m",
  "sole_material": "Fate_BaseBody_Neutral",
  "move_sha256": "<exact signed Move source SHA-256>",
  "heel_flat_toe_local_m": {
    "heel": [-0.0021942561, -0.0019689472, 0.0795630068],
    "flat": [0, 0.0781256706, 0.0410046466],
    "toe": [-0.0022510723, 0.1439239532, 0.0052401926]
  },
  "stance_keys": [[0,0],[0.15625,0],[0.3125,1],[0.46875,1],
                  [0.625,1],[0.78125,2],[0.9375,2],[1,2]]
}
```

The numeric positions above are actual reviewed **left** Body-v03 Blender
source landmarks, not runtime vertex indices. The matching right source
coordinates have mirrored X. The 0→1→2 parameter represents heel→flat→toe,
interpolated linearly in normalized stance progress. Legacy contact windows
remain unchanged by loading this feature. For the unadmitted v03 study the
candidate phase windows are [0,.4) and [.5,.9), and the source's 24Hz
heel/flat/toe keys map to the progress keys above. Only explicit player
contracts with both feet and exact existing signed Move SHA may enable the
new path; fixed offset and reviewed pivot are mutually exclusive, and the
existing routed fixed-toe surface feedback is not a compatible contract.

## Verified bind geometry and source integrity

The loader resolves each local landmark against the actual signed imported
rig's indexed material vertices. A vertex must be rigidly weighted to
the named ankle; both its inverse-bind local coordinate and skinned bind
model point must match the supplied coordinate within 0.5mm. The three
points must be distinct and correctly ordered along actor-model forward,
inside the material's rigid low sole band. This does not assume a Blender
vertex index survives GLB export splits. The old neutral body's material is
not necessarily shoe-exclusive; the rigid ankle and actual low surface
requirements prevent selecting a general body/ankle point. Unsupported
versions, mismatched Move SHA, invalid windows/keys/landmarks, aliased
legacy fields, a missing foot, or enlarged reviewed correction/slip caps
are rejected. New path maxima are the existing original review values
.08m correction, .12m/s planted and .6m/s support-edge slip. The existing
3mm vertical and 12mm measured foot-slide acceptance budgets are unchanged,
not replaced with a weaker score.

## Runtime ownership

The old ankle-lock step and numeric legacy path are not modified; a
separate contact anchor is owned by the reviewed solver. Both the live
phase and actual displayed/exposed phase must be in the authored stance.
The displayed phase selects the actual contact offset; held pose foot
orientation is not replaced by an unexposed future pose. When the pivot
changes, migrate the horizontal anchor/held bridge only by the difference
between the old and new ankle-local point transformed at the **same current
reference pose**. That difference is a rolling contact transition, not
actor travel; genuine translation remains measurable. Preserve authored Y
and orientation (reject >3mm solver Y deviation), leg lengths, physical
root, original support cap and only the actual bounded reference rebase
(not a blanket extra .18m allowance on held/publication bridges), protected
spring/cloth branches and existing pose collision callback. Finite singular
or nonaffine displayed/reference ankle bases, invalid displayed timing
(nonfinite, zero or above .05s) fail closed. The actual V03 neutral signed
MASK texture is fully opaque (alpha 255); a generic future masked sole needs
separate signed UV/alpha cutoff validation before use as a surface oracle. If either phase is airborne/discontinuous,
release immediately without legacy held-release grace. The editor displays
the reviewed contact contract read-only, and existing descriptor save
preserves its authored JSON when other fields are unchanged.

## Gates

`fate_native_reviewed_support_pivot` covers the actual source offsets and
phase keys, interpolation and invalid inputs, same-pose pivot migration
versus >12mm real residual at the original cap, exposed/held/airborne
behavior, unchanged original 17-key vertical curve and existing solver
constraints. Existing support-foot/skin tests continue unchanged.

Optional `FATE_NATIVE_TEST_REVIEWED_PIVOT_PROJECT` enables
`fate_native_reviewed_support_pivot_geometry` on the actual private signed
Body-v03 diagnostic cooked Project. It verifies asset and existing Move
hashes, actual imported rigid sole geometry and a read-only in-memory native
Project parser candidate (no disk edits, no motion admission). It does not
claim physical running composition, skirt/cloth acceptance or visual
quality. Those require the independently reviewed new gait source,
actual presented 60Hz/12Hz geometry and existing 168/336 runtime gates.
