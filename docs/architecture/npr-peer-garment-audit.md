# Read-only native peer garment verification

This diagnostic uses the published native CharacterGpu garment cache after
both independent actors have joined and published their exposures, before
submit. It does not advance, resolve, alter, or freeze either simulation,
and does not modify the camera, role placement, render passes or signed
assets. Actual garment geometry is tested in both directions against the
other role's body primitives on the signed body material slot and stream,
using its original alpha-mask cutoff and UV interpolation. The coordinate
transform uses the same bx model rotation and a shared relative origin.
Unsigned body materials, non-garment meshes, garment-on-garment contact,
camera-local face correction and deep-body penetration recovery are not
covered. Triangle pair counts are diagnostic, not a measure of perceived
art quality or all physical contact.

## Entry

On an original doorless two-physical-locomotion-role signed project, execute
the native headless smoke path with:
- `FATE_NATIVE_PEER_GARMENT_AUDIT=1` reports the count in either direction.
- `FATE_NATIVE_PEER_GARMENT_AUDIT=clear` additionally fails if any audited
  pair intersects, or a frame is omitted.
- `FATE_NATIVE_PEER_GARMENT_POSITIVE_CONTROL=1` requires either audit mode.
  It queries four sampled actual published frames at four hypothetical peer
  offsets, leaving the real scene unchanged. Each direction must detect
  nonzero contacts at least once. It is a sensitivity diagnostic, not an
  instruction to physically overlap the actual roles or a resolution method.
- Unset flags leave ordinary Play and render untouched. Invalid flags,
  unsupported single-role / nonphysical projects, and non-headless paths
  reject explicitly.

The simple signed-stream CPU test covers intersections, separation, alpha
cutout, rotated large world origin, independent index validation, and flag
combinations. Real isolated native two-Shino-asset-variant tests exercised
nearby, opposing and distant routes, 168 true published frames and two
directions per case, 7732 signed body triangles per direction. Each case
measured zero intersecting pairs; all prior dynamics and twelve full-size
actual images per run were identical, including a distant no-audit control.
The sensitivity control measured 23 nonzero cases out of 32, peak 406,
with both directions detecting known hypothetical overlaps; real motion and
pixels unchanged. Formal source, build, entry, full regression and relocated
bundle evidence remain separately required. This is not arbitrary-rig or
final artistic/hardware approval.

### Formal acceptance, 2026-12-24

The integrated Linux Release runtime SHA-256
`bd2667f829430ddbae49d495aa33b7ec93694a696881ffaf15121466dc8af5d9`
passed the geometry and flag test, real invalid flag, orphan positive
control, and unsupported single-role rejection. All three original near,
opposing and distant routes completed 168 native frames with strict zero
intersections; their original complete per-frame logs and twelve actual
RGBA captures each matched earlier measurements. The near case repeated
the sensitivity controls without changing actual geometry. All registered
167 native tests passed in two planned runs of 110 and 57 tests on the exact
same binary; no failure or skip, registered names checked. The 56-file
signed source-hidden relocated package repeated the strict near audit,
actual 168-frame dynamics and 12 captures with the same SHA-256
`096548b4d29305eb041ee7d786fcaa453e0fa7ab5f389583cdb3314fe9899ce9`.
The scope exclusions above remain open.
