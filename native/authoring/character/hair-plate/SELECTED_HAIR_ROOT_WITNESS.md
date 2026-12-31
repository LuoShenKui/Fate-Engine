# Explicit selected scalp root witness (opt-in source inspection)

The existing closed volume lock authoring tool validates the actual root ring
against a neutral scalp and retains the automatically found competitive local
triangle IDs, but it does not let the artist explicitly choose a source triangle
and retain a barycentric attachment witness. This independent companion supplies
that missing workflow without changing the canonical HairPlate or Closed Volume
Lock modules, the v0.7 default registration or any contact threshold.

## Local artist steps

Explicitly register `fate_hair_root_witness.py` after the original
`fate_hair_plate.py` and opt-in `fate_hair_volume_lock.py` are already
registered. In **Fate Hair > Fate Selected Hair Root (opt-in)** explicitly
choose the actual local static neutral scalp and tagged artist wire root guide.
The scalp must meet the existing canonical neutral mesh/transform requirements.

1. In scalp Edit Mode select one *actual existing triangular polygon*, without
   inferred diagonal, and place the 3D cursor on the desired strict triangle
   interior. Exit to Object Mode, leaving that one triangle selected and scalp
   active. Cursor may be at most 0.25 mm off the selected triangle plane; strict
   positive barycentric weights exclude the edges/ambiguous boundary. The
   operation only measures the projection, never moves the cursor or snaps the
   artist source.
2. Capture explicitly to a new local JSON file. No overwrite, auto export,
   source modification, geometry creation or root placement. Both sources are
   explicit; no scene object is inferred from the stored document or names.
3. Select the same exact source scalp and root guide and review the saved JSON.
   Review uses the originally captured cursor and polygon, rederives every
   witness field, and refuses changed source names, transform/world geometry,
   actual raw topology/face ownership, guide material/ring/transform/tolerance,
   or modified barycentric/world fields. Moving the current artist cursor
   elsewhere does not alter the captured choice.

The selected triangle must be one of the actual root-center nearest competitors
using the existing canonical 0.25 mm band. The explicit anchor must be within
the existing root tolerance (1–8 mm), and the selected scalp outward normal
must agree with the actual declared root tangent. The exact canonical nearest
root function still validates *all* root ring points, normals and competing
disconnected scalp surfaces. This companion does not call or modify the closed
loft evaluator; the witness explicitly leaves non-root scalp contacts and full
loft review false. Subsequent canonical preview/geometry audit still rejects
every non-root scalp intersection. The witness cannot be used to exempt later
intervals; no automatic rig association, skin binding, artist acceptance or
runtime signing is implied.

## Actual synthetic proof

Blender 4.3.2 actual capture/review operators and independent cold reopened
synthetic source both exit 0. Actual selected triangle index 0 with ordered vertex
IDs [0,1,2] and actual root-center competitive set [0]. Barycentric weights
[0.42500004, 0.12499997, 0.449999995] reconstruct the selected world anchor
(15.0 mm, -10.0 mm, 0 mm), actual root-center distance 1.00 mm and canonical
whole-root maximum gap 1.00 mm, within the explicitly selected 4 mm tolerance.
All 18 actual negative cases rejected. In particular a separate scalp with the
same valid root but a crossing later scalp plane produces a valid *root-only*
witness and the existing canonical loft function still rejects non-root
intersection. Capture/review preserved source geometry, selection, material,
transform and source signature; no geometry created. Existing HairPlate and
Closed Volume Lock code remained registered/unmodified; source and witness
file hashes remain exact across cold reopen. No binary fixture is committed.

From repository root, reproduce via fresh output:

```sh
D="$PWD/native/authoring/character/hair-plate"
OUT=/tmp/fate-selected-root-witness-fresh
blender --background --factory-startup --disable-autoexec -t 1 --python-exit-code 2 \
 --python "$D/test_hair_root_witness.py" -- "$D" "$D" create "$OUT"
blender --background --factory-startup --disable-autoexec -t 1 --python-exit-code 2 \
 --python "$D/test_hair_root_witness.py" -- "$D" "$D" cold "$OUT"
```

Source-only evidence in `actual-selected-hair-root-witness-receipt.json`.
