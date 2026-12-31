# Fate DCC 0.8 opt-in selected root witness dependency

Existing 0.7 local extension packages the exact closed volume lock and
independent curved eye patch source modules as optional tools, but the
subsequent selected scalp triangle/barycentric root witness is not included.
The 0.8 wrapper packages the exact already-proven bounded JSON canonical
source and binds it to the exact packaged volume lock and HairPlate helpers.
The old package and canonical source code remain unchanged.

Three companions are disabled by default. Root witness registration explicitly
requires owned VOLUME_LOCK registration. No automatic parent enable, no
adoption of independently registered standalone RNA, no source operations,
no file output or geometry generation. An explicit request to disable volume
while root witness (including independently registered conflicting RNA)
remains active is refused, preserving state. Remove root first. The extension
unloads own registrations in reverse dependency order, not writing preference
flags on unload. Cold explicit preferences restore in dependency order; a
saved root=true/volume=false state is refused before any optional class
registration, independent base/wrapper registration rolled back and no
implicit preference file rewrite. Actual root witness capture/review remains
the existing exact canonical source operator, not a duplicate implementation.

Source-only package includes the exact module, wrapper and provenance,
changes no native/artist source assets, and has no production signing or
visual approval. Prior 0.7 package is not overwritten or rebuilt.

## Reproduce actual cloud lifecycle (after native build releases CPU)

Use a fresh isolated Blender user resources/config/extensions directory and
local repository `fate_local`. Build only from exact pinned canonical
sources. From repository root:
```sh
D="$PWD/native/authoring/character"
python "$D/extension/build_extension.py" \
 --studio "$D/studio/fate_technical_art_studio.py" --pigment "$D/pigment/fate_artist_pigment.py" \
 --motion "$D/keypose/fate_keypose_authoring.py" --garment "$D/garment/fate_artist_garment.py" \
 --retopo "$D/fate_face_retopology_workbench.py" --hair "$D/hair-plate/fate_hair_plate.py" \
 --eyelid "$D/fate_artist_eyelid_review.py" --hair-volume "$D/hair-plate/fate_hair_volume_lock.py" \
 --eye-patch "$D/fate_artist_eye_patch.py" --hair-root "$D/hair-plate/fate_hair_root_witness.py" \
 --license "$PWD/LICENSE" --template-dir "$D/extension/source" \
 --output /tmp/fate-v08-source-package-fresh
```
Generate the existing exact canonical synthetic fixtures using their own
documented tests (closed volume lock, independent eye patch, and selected
hair root witness with bounded-JSON hardening). Pair each saved source
with its actual create receipt, and the root fixture with its actual JSON
witness. Install the 0.8 ZIP into the explicit isolated local repository
without enabling it. In the same isolated prefs environment:
```sh
blender --background --disable-autoexec -t 1 --python-exit-code 2 \
 --python "$D/extension/test_root_witness_dependency_installed_08.py" -- install \
 "$ISOLATED_BLENDER_RESOURCES" "$HAIR_BLEND" "$HAIR_CREATE_RECEIPT" \
 "$EYE_BLEND" "$EYE_CREATE_RECEIPT" "$ROOT_BLEND" "$ROOT_CREATE_RECEIPT" \
 "$ROOT_WITNESS_JSON" "$FRESH_PROOF_FOLDER"
blender --background --disable-autoexec -t 1 --python-exit-code 2 \
 --python "$D/extension/test_root_witness_dependency_installed_08.py" -- cold \
 "$ISOLATED_BLENDER_RESOURCES" "$HAIR_BLEND" "$HAIR_CREATE_RECEIPT" \
 "$EYE_BLEND" "$EYE_CREATE_RECEIPT" "$ROOT_BLEND" "$ROOT_CREATE_RECEIPT" \
 "$ROOT_WITNESS_JSON" "$FRESH_PROOF_FOLDER"
```
Repeat local install in a *different* isolated Blender preferences
folder, initially disabled, to exercise deliberately inconsistent saved
preference state: same arguments with modes `invalid-save` and then
`invalid-cold`, separate fresh proof output. Actual startup must log the
explicit saved dependency refusal; test verifies no partial registrations,
no prerequisite activation, unchanged unrelated scene and preferences file.
All exact fixture binaries remain private generated synthetic test outputs,
not part of any package or committed proof.

## Actual Blender 4.3.2 result

After fixed native checkpoint 357 completed all 89 selected CTests and
released CPU, the bounded local extension runner completed exit 0.
Actual Blender CLI build and validation produced the 108,409-byte 17-file
source-only package SHA-256
`17c604679dbe73844cb27a60b55c6a0b0e5dbbc8d17ddf2174fe736265d1c75e`.
Relative to the exact prior 0.7 ZIP, only the four wrapper/manifest/README/
provenance files were changed and one canonical root-witness Python file
was added. All ten canonical modules were byte-exact, no asset files
included, and the prior package hash was unchanged.

Actual isolated install/lifecycle and independent cold both exited 0:
all three companions off by default; explicit dependency ordering,
unrelated scene geometry/metadata/selection signature unchanged during
registration; complete and single-Operator standalone RNA conflicts
preserved; actual injected own partial registration rolled back;
dependent parent disable refused without changing flags. Actual prior
hair/eye/root fixture reviews and their input file hashes exactly replay.
Actual selected-root capture from the prior synthetic root source yields
the precise previously captured UTF-8 JSON SHA-256 `b6e4b287…`
without changing the saved source. Actual no-overwrite, oversized/huge
numeric JSON, stale root-guide cases were refused. Eleven actual lifecycle/
review negative cases and two provenance build negatives passed.

The independent cold process restores the explicitly saved consistent
volume→root opt-in and replays all three fixture reviews. Actual unloading
order root→volume was observed, while re-enabling after Blender removed the
preference entry kept safe default OFF. Separate isolated malformed
preference cold start logged `Saved optional preference for ROOT_WITNESS
requires explicit VOLUME_LOCK`, left no partial base/wrapper/optional class
or property registrations, did not automatically activate the prerequisite,
and left original unrelated scene and saved preferences file byte-exact.
Both test processes for the malformed setting exited 0 because the failure
and rollback were the expected outcome.

This is a reproducible installed extension lifecycle proof, not manual
artist desktop usability, runtime admission or artistic approval. No
fixture/source asset binaries included in the source-only patch. All new
working artifacts fit within 2.7 MB of /tmp. See
`actual-root-witness-dependency-08-receipt.json`.
