# Actual abstract DCC fixture trial 1 — stopped before source creation

Exact source commit `6c37772126d8ba010253125d8a8d1ddb8b9bc4fe`, tree
`fb952e4ea62238fe4dfb09a6fe970e4d3e9112c9`. Cloud Linux Blender 4.3.2,
factory startup/background, disable autoexec, one thread, Python exit
code 2 and bounded 90-second process. Fresh isolated output only.

Exact script SHA-256s:
- blender_generic_multisurface_probe.py: `8db669c1e8ecc6adbe19fbb5dd3e70c5f02929978afa97609a4ec88df0c2cef2`
- verify_generic_multisurface_glb.py: `0168a25234cb8c23284c7ae23a77ee30a75ddb325a65a0817a973987f1df46d9`
- preflight_original_dcc_glb.py: `3b1c70d82f571118a9ca36bc2db95cbf10c9b5a051510da73e890c5fa30313bd`

**CREATE FAILED, actual process exit 2.** Raw create log SHA-256:
`8e84141d5a09f5e75d80d66d6b7d3c7412d7662c75a5ee9b3bb7c15b2d3da8c4`.

Path-free diagnostic: `factory_guard()` (line 88) raises
`ValueError: Unexpected factory datablock inventory`. Earlier
factory object/name/type predicate returned true; the following
aggregate datablock-name predicate did not. It checks exact mesh,
camera, light, collection, world and material inventory. The raw
failure does not identify the individual mismatched datablock yet.
Guard runs before object deletion, source fixture create, or save.

No source workfile, measured witness, GLB, stage or cold result was
produced. No second create invocation in this trial; later read-only inventory diagnosis is separate. No normalization or lowered
raw gate. No human data, native build/actual, signed or artistic result.

At this first failure, next planned step: separate tiny read-only pristine factory inventory diagnostic,
actual names and data ownership, no deletion/save. Adapt only to
observed known factory defaults if independently reviewed. Keep this
first exact failure; stock exporter compatibility remains unknown.
