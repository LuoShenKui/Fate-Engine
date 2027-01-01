# Independent exact raw-GLB comparison (initial restricted profile)

Run pure Python test (no Blender or native executable):

    python -B test_generic_multisurface_raw.py

The comparison function takes GLB bytes, witness JSON bytes and their two
independently supplied lowercase SHA-256 values. Witness identity and
source/GLB correspondence are not a signature, proof of provenance, a
trusted executable or source-admission token. A real caller must obtain an
independently measured source witness from the actual authorized source
and verify its own source hash. The supplied positive tests specify an
original abstract witness from design constants without reading any
exported fixture data, then compare separate/shared skin raw bytes. No
human landmarks or weights in this module.

Witness schema `fate.artist.generic-multisurface-source-witness.v1`:

- `source_kind`: `abstract-authored` or `externally-measured`;
  `source_sha256`: exact source identity supplied by witness author
  (actual source file is outside this pure byte-comparison API).
- `nodes[]`: stable ID, exact node name, kind structural/deform/surface,
  parent ID/null, independently measured proper rigid column-major
  world matrix. Arbitrary skeleton topology; no humanoid names or count
  requirement. Structural nodes never appear in palettes in this initial
  subset. All declared deform nodes have actual positive source weights.
- `surfaces[]`: stable ID, node ID, exact expected palette joint-ID set,
  allowed positive IDs and optional exclusive ID, material name/neutral
  base RGBA, indexed vertices (target-space float32 position, normal,
  UV0 and raw positive named weights), oriented triangles. Source witness
  stores the actual target-coordinate conversion explicitly, not a new
  coordinate transform in the verifier. A rigid exclusive surface has
  exactly one positive unit joint on every vertex, never foreign weight.
  Source corner equality is exact target float32; weight epsilon 2e-6,
  rest/inverse bind epsilon 2e-5. No duplicate positive IDs; repeated
  valid zero padding slots are legal.

The reviewer uses the existing pure GLB accessor reader, independently
checks duplicate JSON members, exact selected scene graph/raw inventories,
all actual node ownership, each palette and actual inverse bind against
the owner mesh world, all four raw slots and actual raw sums before the
native decoder's normalization, oriented position+normal+UV corners,
source named weight correspondence, exact complete indexed geometry.
Unconsumed raw objects, meshes, skins, materials, accessors, views and
unexpected BIN payload are refused. This deliberately supports one
indexed primitive per distinct surface, one opaque neutral material slot
per primitive (actual shared material permitted if same witness name/color),
dense tightly packed explicit float32 position/normal/UV/weight streams,
no sparse/morph/texture/extension/animation or second weight set.
No explicit byteStride; exactly one distinct accessor per dense bufferView (repeated references to that same accessor remain legal), all vertex attribute starts are 4-aligned both relative to view and absolute to buffer; POSITION min/max required; optional names are bounded labels, and any bufferView target must match its actual semantic (vertex/index, none for inverse binds). Incompatible accessor/view role aliases are rejected. BufferViews cannot overlap; only zero alignment padding not exceeding
three bytes outside complete used views is accepted. A larger DCC export
profile (e.g. interleaving/quantization/morphs) requires separate review,
not silent coercion.

No production V1 or native importer changed. This is not an actual
Blender/native graphics/pose check. Neutral base material name and color
are compared, but no material lighting/render agreement is asserted.
No independent source capture, actual cold DCC or signed runtime
admission yet. The existing separately staged native abstract probe
remains the later native counterpart; this validator never substitutes
a successful raw check for actual native skinning.
