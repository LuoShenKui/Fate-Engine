# Fate Stable Hair Atlas — opt-in companion for Hair Plates

The existing canonical Fate Hair Plates tool already supports actual artist
Bezier lock curves with per-knot radius/taper, tilt/twist, width and root axis,
lateral cross-section camber, explicit material role, strict actual scalp
attachment and plate nonintersection, and independent paint seams. Do not
replace it, or treat its synthetic strip as final character art.

A practical authoring gap is that its default assembly packs UV islands
using current selected-lock count and current alphabetical object order.
Adding/reordering locks can move a previously painted island. This separate
companion preserves the canonical 0.6 tool and its automatic UV behavior
bit-for-bit. It provides a named, pixel-allocated, stable painting canvas.

## Artist workflow
1. Load/register the currently shipped standalone `fate_hair_plate.py` module
   (or use the existing registered canonical module). Load/register
   `fate_hair_stable_atlas.py` in an isolated Blender 4.3+ session; it is an
   opt-in companion, not installed by changing the existing 0.6 wrapper.
2. Model each broad lock using the existing Hair Plate guide and edit its
   actual cross-plate camber, Bezier control handles, widths, radius and
   twist. Assign a material with the current explicit HairBase/HairDetail
   role. Artist shapes, root attachment and scalp geometry remain authoritative.
3. In **Fate Hair > Stable Hair Atlas**, choose a power-of-two atlas dimension
   (128–4096) and padding (2–32 texels). Enable the reservation on each guide;
   assign stable lock ID, a human-readable group ID and integer pixel
   allocation (x, y, width, height; y is bottom-left). IDs are artist data,
   not Blender object-name inference. Choose wider/taller rectangles for
   hero locks, maintain negative space and enough padding for texture painting.
4. Every opted-in guide in the current scene reserves its rectangle,
   including currently unselected/hidden ones. Duplicate stable IDs,
   overlaps, out-of-bounds or too-small rectangles and material-role mismatch
   fail closed. Touching outer rectangle borders are allowed because painted
   interiors are inset by the declared padding. This is one explicitly shared
   atlas allocation space; independent atlas sets require separate authoring
   canvases rather than an ambiguous implicit alias.
5. Select a subset of guides and use **Build stable-atlas draft**. Existing
   geometry assembly, actual plate cross-section, local arc-length V and material
   semantics are reused; only the UV mapping changes to the declared rectangle.
   No selected-count or lexical-order packing. Adding/reordering an unrelated
   nonoverlapping lock preserves every previous lock's original full vertex,
   material and UV corner data exactly. Added lock selected can produce a
   new preview; the earlier preview remains valid if its selected source and
   reservations are unchanged.
6. Audit and export a new review JSON; save the .blend separately. New draft
   has its own marker; it cannot pass the previous auto-pack review and vice
   versa. Changing a selected allocation, geometry, material or scalp makes
   the old review stale; editing the preview UV/material/face/seam fails.
   Selecting a new compatible group is not an authorization to sign or replace
   the original Fate runtime asset.

This tool is an authoring/source witness only. It does not prove a beautiful
hair silhouette, painted pigment, independently posed spring/skin rig,
head/shoulder contact, GLB exported UV0 correspondence, native load or Cook,
nor material signature. Those remain separate approval gates. No external
model, private reference, or derived real character assets in the fixture.

## Actual bounded Blender test
```sh
B=/path/to/blender
CANONICAL=/path/to/original/hair-plate
OUT=/path/to/new/private-proof
"$B" -b -t 1 --factory-startup --python-exit-code 9 --python test_hair_stable_atlas.py -- build "$OUT" "$CANONICAL"
"$B" -b -t 1 --factory-startup --python-exit-code 9 --python test_hair_stable_atlas.py -- reopen "$OUT" "$CANONICAL"
```
Fixture uses a plain synthetic flat scalp panel and three independent actual
editable guide curves. Tests actual legacy and new review, per-lock binary
vertex/material/UV fingerprints before and after selection-order permutation,
added unrelated prior-lexical lock and existing source rename/rebuild,
wrong overlap even when unselected, duplicate/missing IDs, wrong role,
out-of-bounds and padding, stale allocation and tampered preview,
old/new review isolation, actual UI exports (refuse overwrite),
unregister/re-register and cold open with automatic scripts disabled.

## Actual 4.3.2 source proof completed
Both background Blender processes exit 0, with no raster/GPU. Canonical
Fate Hair Plates source SHA256 66f591ca64521a979fc2bfc8c5c57a9e7e867adc95abffaaffcbcf1fcaa0ece6
unchanged. Actual two existing lock fingerprints:
- lock.alpha 429d83ff041f53439c4c2b9f7394bc9e39a15df44393af7cf1b24bac12d4b733
- lock.beta cd8a0a4da115f315d615b654ce7dc5320156a2a06258d150180fc0c7932eb810

Selection order permutation and new unrelated lexically earlier lock leave
those exact per-lock binary vertex/material/UV corner fingerprints unchanged;
renaming an original guide and rebuilding preserves all three. Original
two-lock preview review remains exact with the new global reservation.
Actual independent cold reopen rechecks prior and combined exact fingerprints,
legacy automatic preview, saved report and unchanged source file.
13 actual negatives rejected, including overlap of a currently unselected
guide, wrong stable ID/material/UV/rectangle, old/new preview marker alias,
and occupied export. Proof JSONs include only synthetic names/hashes:
`proof-stable-atlas/receipt.json` SHA256 a5c7461860b8799dc4fa816d1f1190014da539a3bad241d47a4ae7f28347c898;
`proof-stable-atlas/cold-reopen.json` SHA256 91e7e667dcee35f9bacc1515a63236c0718c2cbceedb21ae3fa2e826f713649e.
Actual private synthetic workfile SHA256 84f5c8d0f42d0b63ba674f1fbb451e041d2808db525abdcee965b8ccf444951a
(not included). Build log SHA256 b42640b3e2d9590e667efda41c083136d3fb4f2a46aaabc96fadd1df612f38ec;
cold log SHA256 3a4ce74459206af721dbdf2932794cf016ac721148cf3beb840b058757359fdc.
No beauty, native import, binding, signing or production character approval.
