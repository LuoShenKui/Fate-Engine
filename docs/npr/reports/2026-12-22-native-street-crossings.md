# Native street: the road meets a plaza, not a door
This pass gives the station and garden separate curb/platform shapes,
side-street road, crosswalk marks, joints and pavers. Existing asphalt,
buildings and the panorama remain pinned. The new GLB is a plain editable
visual-only static asset, not another renderer or a new package type.

The junction reuses the byte-identical Quaternius CC0 original asphalt image
and the same three-metre world UV phase. The intersection skin passes above
existing approach gutters without deleting their source geometry. Every new
triangle stays beyond the authored central walking slice (x ≤ −14 m or
x ≥ 14 m), and none adds collision or navigation obstacles. New artwork outside
the tested route does not yet certify that a player can walk across the whole
side street or onto the plaza; games that open that route need a matching
collision/navigation pass.

```
python native/tools/author_street_crossings.py <verified-sky-street> <new-directory>
python native/tools/verify_street_shop_rows.py <runtime> <old-json> <new-json> <proof-directory> --end-crossings
```

Repeat with `--sprint`; use identical controls and frame timing. Existing
signed inputs must be exact aside from one Recipe visual-only placement and
its two new files. Verify ordinary native Play, F10, deterministic replay and
independent relocated staging separately. This is not final artistic sign-off.
