# Real editor primary model revision workflow test

This optional source-only test drives the production Actor menu and reviewed
primary model modal using the same actual SDL-to-ImGui event queue and pinned
debug item-location rectangles as the existing scene-character editor test.
No production UI or model-revision API is modified for testing.

The runner requires two explicitly provided owner-private, independently
cooked original Projects. It clones the original baseline and copies only
the reviewed candidate manifest and exact GLB payload into the clone, verifies
the payload SHA, and hashes both source trees before/after. It does not provide
a default private art fixture or publish source art.

The actual Vulkan driver requires:
- initial successfully prepared, playable loaded model;
- unsafe project-relative draft refusal without publication;
- candidate review through actual text entry and Review button; the ImGui
  rendered text log must show current runtime, candidate manifest and runtime
  SHA-256 values;
- closing the reviewed draft leaves the initial descriptor/loaded model intact;
- actual Apply prepares the new editor scene and changes the in-memory loaded
  native model SHA to the selected reviewed SHA; exact independent cold reopen;
- actual Undo and Redo load the corresponding prior/new model SHA and pass
  independent cold reopen; Redo restores exact Apply descriptor bytes.
- runner verifies final descriptor differs only in primary asset manifest and
  every other staged dependency and original source file remains byte-exact.

This is a UI workflow and actual loaded model identity check, not an artistic
pixel-quality test. CPU transaction negative tests separately exercise renderer
preflight rejection and signed closure changes.

Opt in at configure time:
```
-DFATE_NATIVE_TEST_PRIMARY_REVISION_UI_BASELINE=/private/original.project.json
-DFATE_NATIVE_TEST_PRIMARY_REVISION_UI_CANDIDATE=/private/reviewed.project.json
```
with Vulkan offscreen tests enabled, then build
`fate_native_primary_character_revision_ui_test` and run
`ctest -R '^fate_native_vulkan_primary_character_revision_ui$' --output-on-failure`.

Initial source verification: actual C++ syntax-only compile using the pinned
native editor/SDL/ImGui/Vulkan dependency headers and Python AST parse passed.
No actual linked UI run is claimed at this checkpoint; the next integrated
editor build must execute the test.
