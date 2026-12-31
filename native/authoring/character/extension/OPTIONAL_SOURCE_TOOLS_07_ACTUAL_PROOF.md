# Fate DCC extension 0.7.0 actual opt-in proof

Current 0.6.0 extension did not include either independently proven closed volume lock or curved sclera/iris source module. Version 0.7.0 now packages their exact canonical source/test digests and binds the exact packaged HairPlate/Retopo helper implementations; existing nine canonical modules/companion files and original 0.6 ZIP are not modified. No art, rejected character, synthetic sample, texture, rig, reference or asset binaries are included in the new 16-entry source-only package.

Both companion registrations default off. Existing Fate Hair's volume-first panel exposes the direct closed-volume enable control; Fate Retopo has a direct eye-patch discovery panel; the same operations are available in Preferences. An explicit enable registers canonical operator classes only; it does not invoke them or create, edit, bind or import any scene assets. A saved user preference restores an explicit opt-in on cold Blender start. Disabling the whole extension removes its own registrations; re-enabling from a removed preference entry safely returns to optional-off. Old source files and custom artist data are unchanged. A conflicting standalone (including only one registered operator RNA) is refused, not adopted/unregistered.

Actual cloud Blender 4.3.2 build/validate/local install exited 0. Actual package is 101,594 bytes, SHA-256 `308ec3e647bf142789737fec08a5c2f8092a60b1300d5a6e0b1cf6814bb15367`. ZIP inspection verifies only two new canonical Python source files and four existing wrapper/manifest/README/provenance changes relative to archived 0.6, with all original modules unchanged. The source-only CLI rejects missing optional canonical arguments and wrong source hashes before output creation. All local scripts ran in explicitly isolated Blender preferences and local extension repository, no network or user Mac.

Actual installed and independent cold process both exited 0. The unrelated default scene object/geometry/material/UV/transform/selection/collection/custom-key signature is exact before/after base activation and optional toggles. Failed explicit tag on unrelated mesh leaves the signature exact. Failed explicit eye review with no selected input necessarily reads Blender's three unset Scene pointer props, materializing only null pointer IDProperty slots in Blender. This is not automatic enable/register behavior or a source asset change; the test records the three null slots, verifies all are None, removes only those test-created slots and then compares the full unrelated-scene signature exactly. No canonical module or threshold modified. All four direct full/partial standalone RNA conflict cases rejected without altering conflicting owner. Both existing synthetic fixture source hashes and canonical review results are exact through actual packaged operators and fresh cold reopening after saved explicit preferences. Integrated tests include stale lock UV, existing receipt no-overwrite and fake opaque iris refusal.

Two initial test setup failures are retained: Python Operator class names are not Blender's actual RNA registration names, so the wrapper now uses actual RNA identifiers for conflict/partial cleanup; the second test identified the Blender null-pointer storage behavior described above, corrected only the test. No artist geometry, threshold or canonical source bytes changed. The actual selected installed test passed all nine runtime refusal cases, and two CLI provenance negatives returned nonzero. This is automated cloud Blender lifecycle evidence, not a manual artist desktop usability test, visual approval, native export or runtime admission.

## Reproduce

Use a fresh isolated local Blender resources/config/extensions directory; never a real user preferences folder. Build from repository root with the existing canonical file arguments and the new explicit source args:
```sh
D="$PWD/native/authoring/character"
python "$D/extension/build_extension.py" \
 --studio "$D/studio/fate_technical_art_studio.py" --pigment "$D/pigment/fate_artist_pigment.py" \
 --motion "$D/keypose/fate_keypose_authoring.py" --garment "$D/garment/fate_artist_garment.py" \
 --retopo "$D/fate_face_retopology_workbench.py" --hair "$D/hair-plate/fate_hair_plate.py" \
 --eyelid "$D/fate_artist_eyelid_review.py" --hair-volume "$D/hair-plate/fate_hair_volume_lock.py" \
 --eye-patch "$D/fate_artist_eye_patch.py" --license "$PWD/LICENSE" \
 --template-dir "$D/extension/source" --output /tmp/fate-v07-source-package-fresh
```
Create both canonical standalone synthetic fixtures using their exact documented `test_hair_volume_lock.py` and `test_artist_eye_patch.py` create commands, each in independent fresh directories. Create an isolated Blender local extension repo `fate_local`; install the 0.7 ZIP without enable. In the isolated Blender prefs environment:
```sh
blender --background --disable-autoexec -t 1 --python-exit-code 2 \
 --python "$D/extension/test_optional_source_tools_installed_07.py" -- install \
 "$ISOLATED_BLENDER_RESOURCES" "$HAIR_BLEND" "$HAIR_CREATE_RECEIPT" \
 "$EYE_BLEND" "$EYE_CREATE_RECEIPT" "$FRESH_PROOF_FOLDER"
blender --background --disable-autoexec -t 1 --python-exit-code 2 \
 --python "$D/extension/test_optional_source_tools_installed_07.py" -- cold \
 "$ISOLATED_BLENDER_RESOURCES" "$HAIR_BLEND" "$HAIR_CREATE_RECEIPT" \
 "$EYE_BLEND" "$EYE_CREATE_RECEIPT" "$FRESH_PROOF_FOLDER"
```
Test checks the actual Blender config directory is inside the explicit isolated resources folder. No fixture binaries are committed.
