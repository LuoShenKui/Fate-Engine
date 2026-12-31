# Actual isolated C++ parser and typed ownership proof
Exact baseline: bf1f8c47b2afb39f93c1200e57ae6f0d1bdc08c0 (fixed357 live source unchanged).
Draft patch SHA256: 0af702dcdfce6490b2eecc9ae68645fa450da4328be8b096d26017a79fbc8c2d.
Actual command (path names symbolic):
g++ -std=c++20 -O0 -Wall -Wextra -Wpedantic -I STAGE/native/src -I FIXED357/repo/native/src -isystem FIXED357/build/_deps/ozz-src/src/animation/offline/gltf/extern STAGE/native/tests/native_eye_overlay_profile_test.cpp -o PRIVATE/native_eye_overlay_profile_test
Compiler Debian g++14.2.0-19. Compile EXIT0, empty compiler output. Run EXIT0, 59 checks PASS.
Binary SHA 384c981f3117e54efd2df7010e82d4e58128f3401100f469118000e866ab0b07.
Test source SHA 1b64097317ed0221883e52130db0830cc3785c9c19bc5e40031c1f8229c65e0e.
Parser header SHA ce362a4b256d2d19a2f83eaef128f9b1a72de1b966e13976c9363b7df8f4878a.
Typed binding header SHA 625b3c20fda6fbb2372caf8a648fe2694c14470c266681dfec953cf25f093794.
Actual parser stdout SHA 67916db688ee8392f886c146003d161d42682445b2efdebb494d33db54871b0f.
No renderer/loader link, native fixture, Vulkan, shipping or art proof.

## ABI build plan
CharacterMaterial adds an optional group/rank member. Every binary built against the previous material element layout is unsuitable for localized reuse when referencing material vectors. Actual Ninja dependency inventory included independently; in direct renderer/project transitive targets alone, 14 known object consumers (scene renderer 2, project8, motion4) include this header. Other runtime/editor/authoring consumer TUs also depend on it. Do not mix previous libraries and changed headers. Preserve fixed357 live outputs; after root-approved safe archival/repin, build exact candidate with ordinary CMake dependency rebuild.

Native targets: fate_native_eye_overlay_profile_test; fate_native_eye_overlay_order_render_test; fate_native_room; fate_native_player; all changed public native tests in ordinary integrated baseline (all impacted TUs automatically rebuilt). Run CTest fate_native_eye_overlay_profile and existing fate_native_npr_overlay_order, then fate_native_vulkan_eye_overlay_order. The latter directly invokes native/tests/run_eye_overlay_order_fixture.py with source root and exact new room/render-test executable paths. Runner creates unique disposable fixture, requires actual malformed signed projects fail with overlay-specific diagnostic and valid 3 projects load, then direct GPU test signed assets. Vulkan 8 yaw, independent source-over controls, exact A/B/A, observed front/quarter and rear blockage, ordinary blue unaffected, same-frame sticky refusal and next-frame recovery. Graph/CTest full coverage afterward, preserving shipping/window/actor/hard-depth/Reveal baseline. Full scene stereo/peer/occlusion positive remains separate gate; art unaccepted.

Publication scope: development-branch candidate source after the verified frozen357 baseline (`7a447ff1e1bea70bb8dd244b549a9a5d5f18c096`, tree `6bd7ded733b1cdcb07fb3cd7dea07dcc1c4d2b5a`). The 59 independent actual CPU checks described above are distinct from the unbuilt production renderer/loader candidate. Independent draft review passed after the two sticky failure fixes; the new signed fixture, integrated build and actual Vulkan renderer test must pass before accepting the feature. Master and the last 89-test build remain unchanged by this source checkpoint.
