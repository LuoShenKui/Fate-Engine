# Actual viewport restoration root-cause correction

On exact e7ec887 production objects with the corrected UI locator diagnostic, actual Original unsigned audition failed on restoration because conditional status text changed viewport size from 891×671 (597861 pixels, empty status) to 891×654 (582714 pixels, 34 status bytes). Camera pose was exact, project clean; original EXIT3 retained (dimension-original.log SHA735b3ed6…).

Fix reserves a stable single-line status strip with full wrapped hover tooltip. It changes editor layout only, does not change scene camera/pose or acceptance thresholds. Isolated actual recompile of editor_workspace.cpp and link with existing source-pinned archives plus observational diagnostics EXIT0; production object c3d2e1f3d8e3d503cbecedb8963107ac9c805aa58e3b5f0ef298ca328a4b6c00. Actual diagnostic executable bdc1386c52562690a0ad689d428087bbdbcaf71b19f7fcca0293fe80cd7e0c47. Source diff SHA198161ccdd94c152ebbdbdc7612b1111236f9a627167e045184f66df6b77e857.

- Original actual SDL/software Vulkan EXIT0: 891×654 restored exactly, 582714 pixels with 0 difference, camera/time/matrices exact, 1591 changed A/B pixels, repeated B and 3 actual static/undo/redo rebuilds exact, 49 source files unchanged. Log 71eb7c20f753eed7c8abc31a4af40736379f9c26e3c76b7bb49335ca72cab46a.
- Held actual SDL/software Vulkan EXIT0: 891×362 restored exactly, 322542 pixels with 0 difference, genuinely newer hidden spring state different but exact original held pose restored, 16 files unchanged. Log 41b0eb5b9b12b8a4d3c8dc817ac312b18faa8033bbe1ad0c7638e29d18e818da.

This is a localized actual corrected-source test, not the next full exact integration run; original fixed-276 five-failure report remains immutable. No art acceptance or device/FPS assertion.
