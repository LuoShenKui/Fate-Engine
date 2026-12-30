# Manual primary character sculpture — ready workfile, not a character

The referenced original Fate head cannot be made appealing by another
procedural head generator or local feature multiplier. Actual registered
neutral front/45°/profile source review showed wrong cranial proportions,
flat mask-like orbit and mouth/nose, receding chin, detached cylinder-like
neck and helmet-like segmented hair. Existing modeling and retopology tools
are already sufficient; the unresolved blocker is professional human artist
judgement in creating coherent original anatomy, expressive shapes, hair
volume and line art. No source modeling in this workfile is claimed complete.

## Practical prepared workspace
The private workfile generator reuses separately saved exact calibrated
Studio source, authorized private guide manifest and registration receipt.
It creates a NEW private artist folder with byte-exact three external guide
images copied by explicit manifest, relative paths to the new .blend (never
packed), and new registration receipt on the same actual landmarks/cameras.
It moves old objects into a single comparison-only collection, hidden from
viewport/render and unselectable by default, explicitly marked Studio-owned
so existing source-stage operation refuses any attempted comparator tag.
Original raw mesh/weights/shape data unchanged. No new geometry generated.

The six new **EMPTY** artist-owned collections are:
1. Head_Neck_Primary_Sculpt — cohesive original skull, eye orbit, cheeks,
   nose, lips, chin and neck masses. Use Blender Sculpt Mode with Grab,
   Clay Strips, Smooth and deliberate reference camera checks. Start from
   artist's own original sculpt block, not the rejected original base.
2. Hair_Primary_Sculpt — continuous crown/temple/nape/hem silhouette,
   asymmetric side part, broad natural volume; no disconnected generated
   strips/tubes. Build separate original hair shell with real sculpted
   volume, make it plausible in front/45/side/rear, then define broad
   flow and overlapping-in-projection structural layers manually.
3. Eye_Lid_Lip_Details — authored actual facial features only after primary
   forms pass. Use explicit Eyelid Review, eyeball proxies and original
   expression support later. Do not try to hide wrong face planes with
   textures/oversized iris/eyeliner.
4. Retopo_Review — independent editable retopo against approved sculpt,
   actual support loops, anatomy and artist controls, existing Studio
   shrinkwrap and snapshot, semantic Retopo topology audit.
5. Hair_Secondary_Accents — only after primary mass visual approval, optional
   existing Hair Plate guides/UV/semantic line art.
6. Approved_Neutral_Source — explicitly reviewed local source meshes,
   canonical roles and shape keys after real visual review. Do not tag
   or export empty collections/placeholders/old comparator.

### Human artist milestones (not checklist-as-art)
- M1 actual head-only registered matching front/45/side neutral clay.
  Sculpt integrated skull, orbit depth, cheek/jaw tension and supported
  lip/chin/underjaw/neck planes. Human visual review must compare the
  private drawing without guessing hidden skull structure from hair
  apex. If visibly wrong, keep sculpt source and reject.
- M2 actual exact same head-plus-hair neutral triptych; rear/360° visual
  review in Blender. Hair is primary silhouette mass first, with
  secondary sculpted flow. Material/pigment is later.
- M3 only after acceptable neutral sculpt, retopologize original mesh
  independently, mark actual face topology/landmarks and eye closure
  pairs, deliberate source role mapping and exact source/export checks.
  Rig seam/pose/native contact/Cook remain separate. Human approval and
  native signed production acceptance still required.

The generator starts the active front camera and selects the empty first
author collection; actual existing Studio camera/guide operations remain
available. The hidden failed original comparison is for occasional visual
diagnosis, never a source mesh; turn it on deliberately for inspection and
then hide it again. Do not set its role or copy its old body geometry as
a newly approved character.

## Actual reproduction (private)
Source: exact previously saved calibrated Studio .blend. The private
manifest contains manual image anchor coordinates and actual local image
SHA. The selection JSON is the explicitly reviewed old head/hair inventory.
Use installed Studio or exact published local Studio source directory.

    blender -b EXACT_CALIBRATED_SOURCE.blend -t 1 --python-exit-code 9 --python prepare_artist_primary_scene.py -- HELPER_DIR STUDIO_DIR build PRIVATE_MANIFEST.json REGISTRATION.json SELECTION.json NEW_PRIVATE_ARTIST_FOLDER

Copy the whole new PRIVATE folder (including local three guide images),
not just the .blend. Cold verify in fresh Blender:

    blender -b NEW_PRIVATE_ARTIST_FOLDER/Fate-primary-manual-artist-workfile.blend -t 1 --python-exit-code 9 --python prepare_artist_primary_scene.py -- HELPER_DIR STUDIO_DIR cold NEW_PRIVATE_ARTIST_FOLDER NEW_PRIVATE_ARTIST_FOLDER/private-workfile-proof.json NEW_COLD_RECEIPT.json

The private folder contains authorized reference crop pixels and comparator
geometry; DO NOT put that folder in public Git. Only the generator,
sanitized aggregate original receipt and an independent portable synthetic
mock layout using synthetic grid guide images are suitable for repo recovery.
No new extension version or production character is part of this handoff.

## Independent painted hair/eye ownership — actual F02 source constraint

Actual separately reviewed original F02 technical composition uses one
shared HairBase material atlas for rear/side wrap and asymmetric fringe.
Read-only actual cooked GLB 512×512 strict texel-centre triangle interiors
show 89.586% wrap coverage, 86.334% fringe coverage, 226,120 common texel
centres / 235,045 union (96.203% IoU), 99.912% of fringe covered by wrap.
Mean interior triangle multiplicities 12.153 and 3.634 reflect intentionally
repeated clump maps and inside/outside surfaces. These are finite-grid
diagnostics, not exact continuous UV overlap measures. A shared procedural
scalar V-band can demonstrate repeating shader/material behavior only,
not independently reviewed per-lock art. See exact source-only occupancy
receipt and audit script. No private texture image or vertex rows copied.

For new coherent **approved artist hair mass**: identify explicit meaningful
outer lock/side paint ownership, mark actual UV seams and assign separate
padded nonoverlapping UV islands where independent lock pigment needed.
If inside/outside or multiple locks intentionally share the EXACT same
paint, declare the shared paint/alias group explicitly; do not silently
duplicate atlases and claim unique maps. Preserve actual skin/rest/geometry,
prove exact source-to-GLB UV0 triangle/corner correspondence and source role/
pigment digest, and review combined paint visually before native material
binding or signing.

Actual F02 Eye_Surface is textured material with semantic Eye but GLB
default OPAQUE (no alphaMode). Native positive eye_catchlight eligibility
requires actual Eye + BLEND + texture. A repeated in-memory technical
diagnostic on another explicitly eligible overlay is not a signed F02
character eye asset. To support final eyes, use independent real artist
overlay geometry with explicit Eye / BLEND / owned base texture and alpha
UV, intended stable native node role and rig binding; inspect actual iris/
lid coverage, neutral/blink/eye pose contact and depth/blend ordering,
then review a separate versioned native Cook. Do not silently change the
existing opaque eye's alpha mode/texture or bypass loader admission.
