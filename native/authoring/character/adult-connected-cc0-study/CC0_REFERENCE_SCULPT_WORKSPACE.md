# Editable CC0 anatomy reference-only workspace

Use exact official Human Base Meshes v1.4.1 archive and upstream blend from
the documented prior reference study. Actual recovery re-runs the historical
selective adult reference script unchanged. All prior receipt fields except
the new saved blend file digest exactly reproduce, including the original
continuous body and bilateral eyes, local topology and Multires level 3.

The separate reference-workspace preparer tags the three reference meshes
with explicit Studio-owned and CC0-never-stage markers without altering their
actual geometry, world transforms, eye parenting or four orthographic
inspection cameras. The body remains genuinely editable in Blender, with the
original Multires intact. No verified Fate_Head rest frame, source material
role, auto pack, image dependency, native skin or runtime admission. The
existing Studio stage command refuses it without an admitted frame; explicit
reference markers also prevent later accidental source staging. No new
geometry is generated.

## Reproduction (local reference files only)

    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 9 \
      --python prepare_cc0_adult_derivative.py -- UPSTREAM_BLEND UPSTREAM_BLEND NEW_DERIVATIVE_DIR

Then use the exact historical receipt stored alongside this source study:

    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1 \
      --python prepare_cc0_reference_workspace.py -- stage UPSTREAM_BLEND \
      NEW_DERIVATIVE_BLEND NEW_DERIVATIVE_RECEIPT HISTORICAL_RECEIPT STUDIO_DIR NEW_REFERENCE_DIR

Independent cold reopen:

    blender -b -t 1 --factory-startup --disable-autoexec --python-exit-code 1 \
      --python prepare_cc0_reference_workspace.py -- cold UPSTREAM_BLEND \
      NEW_DERIVATIVE_BLEND NEW_DERIVATIVE_RECEIPT HISTORICAL_RECEIPT EXISTING_REFERENCE_DIR RECEIPT_SHA NEW_COLD_JSON

Reference-only asset bytes are not in Git; the exact public upstream is
recoverable from documented release/hash. User-private style guides are not
loaded or copied by these tools. Generic source and aggregate proof only.

## Next deliberately original artist work

1. Keep the exact reference workspace unchanged. Make a separate editable
   sculpture working copy, still reference-derived and never a shipping
   mesh. Professional primary form editing must preserve believable skull
   depth, orbital volume, mandibular underjaw, ear and nape/neck continuity
   while deliberately stylizing adult anime features. Old failed analytic
   masks and unapproved eye/lash layers are not substitutes.
2. Actual four-view neutral clay comparisons against the private mature
   reference and anatomy benchmark, before iris/hair/material distraction.
   A professional artist's editable source or genuine permitted interactive
   Blender sculpt session is required for credible shape judgment. Do not
   promise headless scripts can author beautiful anatomy.
3. Once sculpt accepted, construct an independent new Fate quad topology
   manually over the actual 3D sculpt surface. Start from explicitly placed
   eye and mouth boundary loops/landmarks, with broad cheek/temple and
   forehead support, nose/philtrum/chin, ears, seamless head-neck/shoulder
   continuation. Use Blender Poly Build and controlled face snapping or
   live Shrinkwrap on new vertices, never automatic surface remesh/copy of
   upstream topology. The existing Studio retopo draft/snapshot supports
   editable local targets and clean snapshots; use the approved artist
   sculpture as target only once explicitly authorized in an isolated
   source workfile. Keep all upstream/reference objects unstageable.
4. Verify actual neutral topology and orientation, independent UV/morph,
   authored eye/eyelid/blink and deform rig/pose contacts, original asset
   ownership, exact source-to-export checks and native signed admission,
   separately from user visual acceptance. Reference data never ships.

No retopology, artist visual acceptance or native admission is claimed by
the current exact reference-only recovery.
