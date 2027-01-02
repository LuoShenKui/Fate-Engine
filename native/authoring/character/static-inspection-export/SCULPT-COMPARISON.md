# Separate measured static sculpt comparison (source only)

The existing nonstageable posed-only relative-key snapshot command and
v1 base/companion marker semantics stay unchanged. This explicit local
comparison command acquires neutral/posed from the same pinned saved
relative-key source during an independent cold process, using the exact
same source/geometry/UV/eye/normal/protection and conservative overlap
candidate checks and saved-weight restoration. It never applies, saves
or mutates source on disk. No rig/morph runtime/animation, production
admission or artist acceptance.

After independently preparing the existing measured sculpt-request,
explicitly choose a separate canonical JSON frame file with pivot,
radius and front, then provide source, request, fresh private output,
request SHA, frame file and frame SHA to the new background/factory/noautoexec
static_inspection_sculpt_comparison_child.py. The frame input and output
must be in disjoint trees. Use trusted, quiescent owner-local paths
and trusted executable; this is not a hostile filesystem sandbox.

Both actual cold neutral/posed tuples are separately serialized with
the existing measured-triangles and explicit-l2-mask v1 witness schemas
and independent actual disk GLB raw checker. Exact source object/material,
triangle IDs, source corner ID and UV order, original pigments and eye rows
are compared, with actual selected float32 Skin position change required.
The existing fixed metric validation is separately applied to both actual
GLB position streams; the normalized native frame is shared.

The private marker artist-sculpt-comparison.json uses separate schema
fate.static-inspection.artist-sculpt-comparison.v1. It pins source,
request and explicit frame_input external canonical absolute refs
(path, sha256, size_bytes), normalized frame, relative_key, neutral/posed
full role row arrays, and seven fixed relative files with size/SHA:
neutral and posed each selection.json, measured.json, inspection.glb,
and sculpt-comparison-receipt.json. The separate receipt schema
fate.static-inspection.evaluated-relative-key-comparison.v1 carries
actual geometry-protection evidence and independent raw/cross-pair proof.
No claim that a native reader recomputes DCC contacts or artist intent.
All inputs and emitted files are rechecked and the complete fsynced
bounded marker is atomically no-replace linked last, in a private output.
Failure retains evidence but no accepted marker. Native verification,
stageable and art_accepted remain false; unsigned true. This marker is
not a v1 revision and ordinary Play/staging must refuse it.

Next actual acceptance after QA: create the pair in a new output from the
existing exact genuine abstract positive saved fixture and its actual
independently measured request, an explicit valid frame, verify neutral/
posed raw and source equality, strict invalid frame/request, no source
mutation; independently native CPU reader and actual A/B display only
after separate source and actual acceptance. Never fabricate a neutral
artist revision or reuse the rejected real-human sculpt.
