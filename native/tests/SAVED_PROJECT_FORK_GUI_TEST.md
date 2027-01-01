# Actual saved project fork UI acceptance (source, execution pending)

The test uses the established Fate offscreen native Vulkan editor harness:
real SDL event dispatch through production QueueEditorInput, real Dear
ImGui File menu, modal controls, draw lists and actual EditorWorkspace,
with an actual SceneRenderer and Vulkan composite. ImGui debug-location
rectangles locate the genuine rendered widgets, not injected state or
direct helper calls. No OS window or device display is claimed. No fake
controller, artificial GUI image or bypass of the modal is used.

`fate_native_vulkan_saved_project_fork_ui` uses the existing repo-owned
bound fixture, actual signed skinned marker, scene, Door, prop and three
Fidelity presets. It opens the actual File menu and default bound-only
modal, checks that Create remains blocked before acknowledgement, clicks
the actual acknowledgement and Create, observes the verified destination
descriptor in the modal, closes it and confirms the original active
project/session remains unchanged. An independent actual native cold Open
verifies the real created destination. A fresh modal must return to
default bound-only scope.

`fate_native_vulkan_reviewed_hair_catalog_fork_ui` additionally requires
the already pinned authorized B25 and N130 fixture archive options,
materializing the same independent direct-hair test source and exact
three original variants as the existing actual CPU test. It drives the
same genuine controls and verifies:

- default bound-only scope refuses the catalog;
- optional checkbox requires explicit review, and review shows actual
  validated member count, complete dependency count and exact digest;
- changing scope revokes both prior review and acknowledgement; a fresh
  review does not silently restore acknowledgement;
- an isolated valid inactive manifest byte change between actual review
  and Create makes the stale actual reviewed token refuse; the original
  remains active and no output appears; restoring the fixture requires
  explicit re-review, then actual acknowledgement and Create;
- the actual modal reports the verified independent descriptor, the active
  source editor/session/selection/identity/scene/Recipe remain unchanged,
  and the created fork cold-opens and independently reproduces the exact
  digest displayed in the real modal.

The Python test compares exact source and created bound/reviewed file
inventories, excludes unconsumed marker files, verifies no pending staging
folder, and never publishes private assets. Existing CPU tests cover
independent source-hidden ordinary hair selection, Save/Reopen, resource
limits and source/closure negatives. This new work is source-only until
the actual graphics slot and native tests run. No artistic acceptance,
OS-window test, production rendering claim or default behavior change.


## First actual default fixture refusal and isolated correction

Actual source `935dafe545c33c9af85ed019bcc94124a18b8f70` (tree
`fe17611d5ecd27758991021575fcd91b96ba1976`) ran both graphics
tests: the optional direct catalog actual GUI passed in 56.63 seconds,
while default bound-only exited native 3 in 0.18 seconds at the combined
initialization assertion before any GUI interaction. The first actual
raw verbose log SHA-256 is
`5ed6652289e7a69eebdde2ca5ec63da4ff76e7573c5f50aa296703076fe4329f`.

The exact default stage used the CPU-only skinned triangle
SHA-256 `08a10c713e1cf06d1df585fd555dda67587c836998af65bf359f3ad6eabfdd12`
with no NORMAL accessor on either primitive. This is legal in the CPU
skin loader, but source inspection shows the actual character drawing
requires `SkinCharacterNormal` for every vertex during initial bind pose
Update. The first combined initialization assertion did not independently
localize the actual failure to this stage.
The test now uses the **existing** renderable-rig fixture helper from
`native_editor_bind_character_test.py`, already used by the actual GUI
peer/actor fixture. A read-only pure Python derivation verifies exact
temporary marker SHA-256
`8128c4a6785976ad3ca53d385612a3e06799d201d5c8a075701d9f6cd9113160`
with both primitives sharing actual finite nonzero +Y normals.
Only the disposable default GUI marker and its fixture manifest runtime
digest change before baseline inventory. The repository CPU marker,
optional actual B25 case, renderer/loader contract, and all earlier GUI
gates remain unchanged. Initialization diagnostics distinguish actual
ImGui renderer, workspace scene/actor and composite stages. Corrected
native GUI execution is pending its separate test slot.
