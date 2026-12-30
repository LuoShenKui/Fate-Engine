# Signed Studio mock composition acceptance

**This is a technical synthetic fixture, not a character art candidate or a
shipped native executable.** It composes the independent Technical Art Studio
and explicit rigid-head bridge with the existing signed project decoder, actual
Ozz motion, original in-memory identity Cook and exact NativeBundle closure.
The test-only executable is staged at the normal runtime filename to exercise
the real packaging entry point; it does not run gameplay, physics, GPU or the
world kernel.

## Reproduce

1. Reproduce the original B04 outfit rig using the repository's original
   head/body/outfit authoring scripts and use a synthetic Studio export with an
   explicit mapped authored blink. Bind it using
   [the existing head bridge](../../native/authoring/character/DCC_HEAD_BRIDGE.md).
2. Build the opt-in project-side test verifier, including the original
   `native_bundle.cpp`. Configure these paths with the actual generated GLB
   files and already built native World Kernel binary:

       -DFATE_NATIVE_TEST_STUDIO_BUNDLE_TEMPLATE_GLB=/tmp/fate-outfit/fate-original-body-v01.glb
       -DFATE_NATIVE_TEST_STUDIO_BUNDLE_BOUND_GLB=/tmp/fate-studio-bound/character.glb
       -DFATE_NATIVE_TEST_STUDIO_BUNDLE_KERNEL=/path/to/fate_world_kernel

   The include `native/cmake/studio_project_bundle_test.cmake` defines the
   optional target and CPU-only CTest. It must be included after the existing
   project target definition and Python discovery. Build
   `fate_native_studio_project_bundle_test`, then run
   `ctest --test-dir <build> -R '^fate_native_studio_project_bundle$' -V`.
   The same Python driver can run explicitly:

       python3 -B native/tests/native_studio_project_bundle_test.py <repo-root> \
           <build>/fate_native_studio_project_bundle_test <kernel> \
           <original-B04-GLB> <Studio-rig-bound-GLB>

3. The fixture uses only repository-generated character inputs and a locally
   synthesized 2×2 PNG/one-second external Ozz clip. It compares original and
   Studio-bound Projects without changing the motion or material SHA links.
   The real Cook removes source-only BodyFit targets; the cooked material
   descriptor mirrors that defined role clearing while retaining every other
   slot and the exact face-mask reference.

## Observed independent cloud proof, 2026-12-31 China time

The final refreshed synthetic Studio export source hash was
`6b137683b37abfeeff10769a0c81384588967f0731694f6bb79fd826c79a63b6`,
mapping hash `65a995c445b637f855ba208391620bbf104369215be937511f9f6c9df289369c`.
Independent Blender 4.3.2 binding produced
`efe816e132855ee80ce4a01ae999c9d661efa186e43d1c2da18021e6c293219f`
from the repository-generated B04 template GLB
`0882f55b1737a81336904d19f6a6d32d1b7312a8f7c1280a5486566b40409f74`.
The source assets are not modified or published as production characters.

A targeted C++20 link against the compatible expression/camera-fixed CPU
project archive, without editor authoring code (before the subsequent diffuse-normal-guide
ABI extension), with the real NativeBundle decoder, passed:

- 38 joint names, rest local/world ancestry and inverse binds:
  `26cb38ee6d9dbcdc66ab2e79a600fa2bac126bff32c60f5eecfc4a05f76d6452`,
  exact in original, studio-bound, cooked and relocated signed project.
- Five real Ozz sampled joint poses, including a verified nontrivial motion:
  `477ff25260524701943a2f5af75d259a8662801ee3c3730c21fac04aa7d1b809`,
  exact across all stages. Signed external motion digest unchanged.
- Exact signed face field bytes SHA
  `3cf2ba891b921bf2913cf81918ea18b4d8b0f3fa926b424f2578acc352358aba`.
  Six actual scheduled blink samples on the new mock head remained exact
  after Cook and relocation, with 16 positively displaced vertex observations.
- Cooked GLB SHA `de26e1f451c6c1658b25819456b21f7c6cb933c3754c0834465e79d7794d2826`.
  The 15-file private-owner package passed the exact NativeBundle integrity
  and project-read closure gate after moving both the package and its original
  source root; old template/bridge GLBs and unused material source were absent
  from the closure.
- Public redistribution, a modified package GLB, and a missing listed face-mask
  dependency all rejected. Restoring bytes/receipt then passed again.
  An initially missing editable BodyFit role fixture also correctly rejected;
  repaired the fixture, not the engine's acceptance rules.

## Unproved gates

The original physical Project Cook still requires a real matched player
locomotion/walk support/Jolt garment template, and the existing B04 source
lacks the later required painted hair-cap slot. This test intentionally does
**not** weaken those gates. The synthetic static Cook descriptor does not
claim physical driver verification, contacts, complete game package,
runtime-editor GPU interaction or artistic quality. The final exact integrated
CMake configuration, including the newer renderer data contract, must run the
optional test separately.
