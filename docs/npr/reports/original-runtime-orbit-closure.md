# Original signed physical project: actual native orbit and binocular proof

This later gate runs the existing engine rather than a standalone CPU harness.
It verifies a composed street, signed original character/garment, independent
synthetic rig-bound mock head, Ozz motion, Jolt, held presentation and Vulkan
rasterization. **The mock head is not an accepted face.** The rendered mock
exhibits visible absent facial surface/old hair overlap; this is deliberately
not a character-quality or artistic milestone. No private raw/PNG data is
included. Visual product quality, physical GPU FPS, Windows and Metal are open.

## Reproduction

Run the exact integrated native binary next to its generated Vulkan shaders
and Rust World Kernel, with the verified cooked original Project descriptor.
Use a fresh private capture directory outside the Project. On Linux with
Vulkan offscreen support:

```bash
env LP_NUM_THREADS=1 FATE_NATIVE_RENDERER=vulkan \
    FATE_NATIVE_SMOKE_GAIT_PHASE=1 FATE_NATIVE_SMOKE_SOLE_TRACE=1 \
    FATE_NATIVE_SMOKE_SOLE_MATERIAL=Fate_BaseBody_Neutral \
    FATE_NATIVE_SMOKE_STREET_CAMERA=orbit-wide \
    FATE_NATIVE_SMOKE_STREET_POSE_CAPTURE="$NEW_PRIVATE_CAPTURE_DIR" \
    FATE_NATIVE_SMOKE_STEREO_CAPTURE=1 \
    ./fate_native_room --smoke-project-headless "$SIGNED_COOKED_PROJECT" > runtime.log 2>&1
python3 native/authoring/character/verify_original_runtime_orbit.py \
    runtime.log "$NEW_PRIVATE_CAPTURE_DIR" receipt.json
```

The new verifier checks exact frame sequence, winding and held camera update
criteria from the original camera diagnostic, known signed 1.875 m/s jog,
twelve independent native raw pose hashes and twenty-four independent-eye
raw hashes (including exact dimensions and IPD). It runs the existing
`verify_original_physical.py` unchanged, retaining its strict original pin,
strain, clearance, no-retry, contact and core/transition sole limits.
It cannot establish artistic quality from image hashes.

## Actual cloud run

- Integrated engine commit `3842708d`; exact runtime binary SHA-256
  `195a3970aa02c950b7bd55cefdd2249db6703b81261dc40f14e5924fbc2903e2`
- Rust World Kernel SHA-256
  `172bd814db52e2211aad78c6d4c7d379019ebf39184f3546de04c56def012bda`
- Signed cooked Project SHA-256
  `78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6`
- Cooked character GLB SHA-256
  `b7dadcf02a7a91860bc2f12f80352b33201560869dbb77fa572037c4cc40b4a4`
- Actual runtime trace SHA-256
  `b73bb6d04813da5dcbfe37572bc9771e17d7756f24e436c9ee9c38d43e802997`
- Exact raw pose stream SHA-256
  `5238c5d84fd03d280799bffc56fe089567a84f1522b0ef0b5aaddf8d397b73e8`
- Exact raw stereo stream SHA-256
  `059b79031f482060c97e60c6afda772407b475db7b9f7db7e4ddffa4bc29066a`

| Gate | Actual |
| --- | ---: |
| Logical frames / actual physical ticks | 168 / 336 |
| Maximum pin error | 0 m |
| Maximum cage strain | 0.143327534 |
| Maximum mapped strain | 0.158362031 |
| Minimum capsule clearance | 0.00397295132 m |
| Maximum initial contact pairs | 170 |
| Maximum final residual | 0 |
| Physical retries | 0 |
| Left / right sole core frames | 31 / 32 |
| Left / right maximum core slip | 2.000116 / 2.000126 mm |
| Left / right maximum edge slip | 10.000014 / 10.000040 mm |
| Continuous camera sweep | 385.027605° |
| Max per-tick camera angle | 4.010710° |
| Held-pose camera updates | 77 |
| Actual pose captures 1280×720 | 12 |
| Actual eye captures 960×540 | 24 |
| Binocular interpupillary distance | 64 mm |

A six-view subset uses actual logical frames 26, 40, 60, 71, 82 and 105 at
relative azimuths 0°, 56.15°, 136.36°, 180.48°, 224.60°, 316.85°.
The single-actor runtime captures both independent eyes from the same logical
published pose using repeat-exact CPU readback. It does not claim the
multi-actor same-GPU-frame submit path, stereo hardware or stereo FPS.

The original physical verifier accepted the actual trace. A one-byte corrupt
raw image copy and a discontinuous camera trace were both rejected with the
specific expected error and no accepted receipt. Rerunning on untouched raw
outputs produced an identical receipt. Project descriptor/GLB checksums were
unchanged after execution.
