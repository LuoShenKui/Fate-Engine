# Standard anatomy Base V0: neutral artist handoff

Source-only workflow, not a new sculpt or shipping character. It supplements the existing trusted CC0 Base V0 recovery utility: the latter restores neutral anatomy but does not expose editable named selection masks/relative keys or a private artist endpoint capture. The historical exact Base V0 and source receipt are required (not arbitrary self-pinned or recovered container bytes; a new actual recovered Base would require its own explicitly reviewed pin). No private reference images or coordinates are embedded, generated, or included here. See the mature-head reference and artist handoff brief for art objectives.

## Create and independently cold review

Run using canonical absolute paths and the exact existing repository prepare_cc0_standard_anatomy_base.py (the official CC0 anatomy extraction remains in the existing workflow).

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python prepare_standard_base_artist_handoff.py -- create BASE_UTILITY.py BASE.blend BASE_RECEIPT.json facestyle-actual-selection.json explicit-orbit-ring-selection.json NEW_PRIVATE_OUT

The separate workfile contains the actual original continuous body, separate independent eyes, unchanged basis positions, raw topology, UV, rest matrices and Multires settings and actual matched source cameras. It creates exactly three binary vertex selection groups and three **zero-displacement relative shape keys**: orbital/lid, jaw/cheek, nose/lip profile. The selection groups are broad and may overlap, intentionally derived from existing actual anatomical edge paths/cuts with explicit neighboring graph support. They are editable selection aids, not skin weights, not automatic displacements, and not semantically complete eyelid or nostril ownership. The artist must decide the actual local shape. No new geometry, default face expression, or approved result.

Input files are opened only after a read-only saved-library image-name inventory; all unexpected image datablocks are refused before open, and the only possible post-open exception is the recognized empty built-in Render Result. No FILE, MOVIE, SEQUENCE, TILED, GENERATED, other VIEWER, or packed image payload is admitted. All source opens require a real FINISHED result in the exact disabled-autoexec CLI.

Cold review requires its exact generated receipt digest:

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python prepare_standard_base_artist_handoff.py -- cold BASE_UTILITY.py BASE.blend BASE_RECEIPT.json facestyle-actual-selection.json explicit-orbit-ring-selection.json HANDOFF.blend HANDOFF_RECEIPT.json EXACT_HANDOFF_RECEIPT_SHA NEW_PRIVATE_OUT

The cold validator independently reopens the exact immutable original Base and the exact handoff; full actual evaluated neutral level-3 positions/connectivity digest equality is required (local positions and edge/polygon/loop index streams), as well as raw source/UV/world/camera/eye integrity and zero endpoints. This is an actual evaluated neutral witness, not an identity proof for every higher-resolution sculpt displacement data block. It does not validate a future edited endpoint.

## Artist-controlled edit, later private delta review

Do not run another automatic face deformation. In actual Blender, open the handoff and save a distinct private copy. Keep all source meshes, Basis, independent eyes, transform, modifier settings, topology and UV unmodified. Choose one control first, set only that key value to 1, and use the guide group as an explicit selection aid (unlinked to the shape key modifier; Blender key's vertex group field remains empty). Existing guide envelope allows nearby support; do not demand exact zero on intended moving support. The artist may narrow the selected guide mask; it must remain within its initial actual broad envelope. If more support is necessary, plan and independently review a new envelope, never silently expand. Other keys stay zero; do not change topology or apply Multires/Dyntopo. Actual interactive sculpting requires an available authorized Blender UI or an artist-supplied editable copy; this script cannot create artistic judgment.

Prepare private declaration JSON, no automatic source substitution:

    {
      "kind": "fate.standard_base.artist_edit_declaration.v1",
      "handoff_receipt_sha256": "<exact prior handoff receipt>",
      "edited_blend_sha256": "<exact separate artist edit file>",
      "selected_key": "ART_Orbital_Lid",
      "artist_declared_author": "<author label>",
      "artist_declared_intent": "<specific visual region objective>"
    }

Then export only the actual nonzero ordered raw body-local indexed delta rows for that one key to a fresh **private** output; no modified mesh export, no native stage:

    blender --factory-startup -b --disable-autoexec -t 1 --python-exit-code 2 --python prepare_standard_base_artist_handoff.py -- export_delta BASE_UTILITY.py BASE.blend BASE_RECEIPT.json facestyle-actual-selection.json explicit-orbit-ring-selection.json HANDOFF.blend HANDOFF_RECEIPT.json EXACT_HANDOFF_RECEIPT_SHA ARTIST_EDIT.blend DECLARATION.json EXACT_DECLARATION_SHA NEW_PRIVATE_OUT

A genuine selected key value of 1 with at least one nonzero finite delta is required. Other keys must be zero, the neutral Basis and independent eyes exact, all deltas inside the selected actual guide mask, and the full actual evaluated neutral unchanged after resetting only the chosen key in disposable memory. Author label/intent are declarations, not verified human authorship. No auto-save to the edited source. The private exported delta is **unreviewed**, not accepted art or technically approved endpoint. Do not publish the artist file, delta rows or private reference. Later technical geometry/contact/eyelid review and matched neutral front/45/profile must independently pass before any stage, product, or visual admission.

## Planned actual acceptance (not yet executed)

- Actual create and independent cold on pinned Base, exact zero keys, binary region envelopes, actual source/eyes and level-3 neutral verified; original file hashes unchanged.
- Refuse wrong source/receipt/selection/handoff digest, edited source path equal to neutral handoff, zero selected endpoint, other nonzero keys, out-of-mask or nonfinite deltas, changed Basis, topology, UV, eye transform or higher-resolution neutral mesh, altered/extra scene objects, unexpected hidden or generated/movie/sequence/tiled/external/packed image datablocks and rig dependencies, existing output directory.
- The delta export is intended for an actual supplied artist edit. Do not disguise a synthetic deformation or zero-key fixture as an artist-authored visual result. No new automated face attempt is authorized by this utility.
