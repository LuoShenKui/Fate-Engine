# Native street: illustrated windows
This is a material pass for the playable native street, not a second scene or
new renderer. Far-side silhouettes, lighting, and the final art review are
outside this pass.

## Asset and pipeline
Generate two revisions of the original doorless street using
`native/tools/author_street_shop_rows.py` with `--continuous-asphalt
--street-landmarks`. Add `--painted-windows` only for the comparison candidate.
Run `author_shino_cheek_candidate.py --side both --left-live-pitch` on both,
then compare with `verify_street_shop_rows.py --window-atlas` and repeat with
`--sprint`. Authoring and evidence-sheet generation use Pillow (13.0.0 in this run).
The generated artwork uses original vector forms, no external photos or logos;
both shop asset manifests identify the original art generator and retain CC0.
Engine-native embedded glTF base color is used. The two rows share the same
512×128 opaque texture with replicated gutters; reflected strokes, indoor
shapes and lit objects are painted, not physical reflection, lighting or
see-through geometry.

The control must match byte-for-byte except for two shop GLBs, two asset
manifests and the pinned hashes in Recipe. The glass positions, other
material payloads, road, actors, choreography and scene parameters do not
change. The comparison checks the published camera and motion traces exactly,
all GPU image checksums and a minimum localized difference during orbit.
A same-frame crop and four-direction card are generated for visual inspection.
Hardware and final art acceptance are separate from this engineering check.
