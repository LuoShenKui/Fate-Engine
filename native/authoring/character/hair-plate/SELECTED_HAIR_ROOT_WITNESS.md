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

## Durable witness byte-limit hardening

Capture and review now share the exact UTF-8 pretty-JSON serialization limit
of 65,536 bytes (inclusive), in addition to the bounded input file read. The
complete bytes are serialized and checked before opening an exclusive new
output file. No over-limit or invalid JSON leaves a partially written output;
existing receipts are never overwritten. If an I/O error follows successful
exclusive creation, cleanup is limited to the file identity created by that
operation. Review also rejects an in-memory or compactly encoded witness
whose exact capture-format serialization would exceed the same bound.

The parser refuses oversized/nonfinite numeric tokens cleanly, and both
capture and direct review reject nonfinite or non-representable Blender
cursor coordinates, including arbitrary-precision decoded integers whose
float conversion would otherwise raise OverflowError. No root/geometry,
topology, contact, stale-source or artist acceptance criteria were altered.
The original exact normal fixture and all 18 prior rejection cases remain
in the regression script. The additional dense scalp test uses actual
connected planar triangle geometry with a valid canonical root, too many
real nearest-competitor IDs to persist under the bound, and the real capture
operator. No fake competitor array or geometry threshold change.

Actual hardening regression, Blender 4.3.2: create and independent cold reopen
both exited 0. 25 actual rejection cases (all original 18 plus seven new
durability/numeric constraints). The dense scalp has 8,649 actual vertices
and 16,928 triangles, canonical root guard passes with 14,900 actual root
competitors and 14,458 center competitors. Its real exact serialized
witness would be 306,288 UTF-8 bytes, and the actual explicit capture operator
rejects before creating an output path; direct in-memory review rejects the
same bound. A 65537-byte actual input file is rejected by bounded read.
A real malformed JSON file containing a 500-digit-power integer is refused
cleanly, as are direct decoded huge integers, nonrepresentable finite Blender
cursor values and actual JSON nonfinite tokens. The normal persisted witness
remains byte-identical to the prior source fixture; both source file and
normal receipt are unchanged on cold reopen. See the separate
`actual-selected-hair-root-witness-json-hardening-receipt.json`; the original
actual source receipt is retained unchanged.
