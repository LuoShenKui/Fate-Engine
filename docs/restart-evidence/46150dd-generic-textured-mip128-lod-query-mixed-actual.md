# Generic textured MIP128 backend LOD-query diagnostic: actual mixed result

**Status: diagnostic FAILED; original ideal minification FAILED separately.**
The two existing magnified/storage regressions PASS. No general minification,
portable sampling, art, product, device or signed-runtime acceptance.

## Exact actual invocation

- Source commit `46150dd633771466a9936dc5b935d610e99f3b4a`, tree
  `736d79322782bbcfd36d0313fbfd11cb13d66cdd`; all 3898 tracked source bytes and
  executable modes checked before/after (source receipt SHA-256
  `675b560f9b6cea808111ba141a889a405d72b27b3460905b1045f06eedf47caf`).
- Cloud Linux, pinned Vulkan software backend; exact same twenty immutable
  old/new DCC input pins as the retained [ideal failure](fb9d44d-generic-textured-mip128-mixed-actual.md).
  All input stamps unchanged on exit (new diagnostic before
  `30b059b6dd97508a988ee802c9b637883d220f438668eee8c101f1967e4d5bc8`,
  after `e979f2232944a537644d07fa93903d73eff2de58b71f051d80b6d63792e2de1a`).
- Build EXIT 0 in 8.024 s: actual Ninja generated one private Vulkan query
  fragment header, compiled one test TU and linked that test. No product
  shader or shaderc recompile. Actual requested targets also included the
  already-current small static mip CPU target; it had no build work and its
  CTest was not run. Executable SHA-256
  `374152f30501bc8dfdd2f57ebf8e6686e137a31de9c0f8a2becd13a5296cb676`.
  Existing production vertex header
  `9e90e1f3f62273dff6c44a62318d043832b430561c4687bb09c3b94784f4feb1`;
  new private fragment header
  `6a611971e126aabb36c24274a4c114358cd665383ee6595309009c7ea916dbee`.
- CTest EXIT 8, 2/3; 5.88 s reported test total. The original strict ideal
  CTest was NOT selected or relabeled.

| Actual CTest | Result | Seconds |
|---|---|---:|
| fate_native_generic_multisurface_textured_raster | PASS | 1.866 |
| fate_native_generic_multisurface_textured_mip_storage | PASS | 1.487 |
| fate_native_generic_multisurface_textured_mip128_lod_query | FAIL | 2.503 |

## What the diagnostic measured

The private fragment used the ordinary character vertex shader, existing
resident geometry, same full-chain texture and sampler, fixed 1280×720
camera, and Q12 encoding of both selected and unclamped ImageQueryLod
components in an actual linear RGBA8 readback. The ordinary color pass
was captured first and reproduced the historical ideal-failure raw color
bytes exactly. Native child EXIT 0; independent Python verification failed
at the final measured-color acceptance assertion, not at shader creation,
texture allocation, replay, query validity, LOD geometry, alpha/exterior,
or storage.

All 32 source mip levels again matched the independent original PNG-derived
expected bytes, including the exact 349520-byte full storage SHA-256
`42732c88449ee669c2c5150a9b3205d8f833b2c7861ee70541a50f4942d01d38`.
Ordinary level-zero color, full-chain minified color and both empty
readbacks reproduced the previous raw hashes exactly:

| Actual readback | SHA-256 |
|---|---|
| Both empty | `7e0c5c204206524325e4056b08df296c65ff9aac7764b7218db9f6e55221f367` |
| Level-zero color | `5fde55e8b66ab061d56023f1d222078fff1fb69c61445603f28c162fc225257e` |
| Full-chain color | `3f45090534e4d05d4136f1e0ad0ed76b328b6f00b295b84a340e95821e96a6be` |
| Private LOD query (new, 3686400 bytes) | `a7af41c79aa039fe122aea84c355aab231471df050fc2fb67de2361081d688a0` |

On each of the four independently decoded owners and both oriented
triangles, 861 eroded interior samples had constant selected and unclamped
Q12 values, both equal to **1.244384765625** (triangle 0) and
**1.4052734375** (triangle 1). These agree with the independently derived
ideal geometric LODs 1.2443747127 and 1.4053387602 within half a Q12 unit.
No fit to observed color was performed or used in the acceptance predicate.

| Owner role | T0 ideal RGB bad | T0 measured total bad | T0 measured max LSB | T1 measured total bad / max LSB |
|---|---:|---:|---:|---:|
| Skin | 12 | 12 | 3 | 0 / 2 |
| LeftEye | 22 | 23 | 3 | 0 / 2 |
| RightEye | 13 | 13 | 3 | 0 / 2 |
| Wing | 19 | 19 | 3 | 0 / 2 |

All ordinary baseline RGB maxima were 1 LSB. Actual query/color exterior
906960 cells, mismatch 0. All five independent counterfactual support
counts remained above 16 per triangle. The 66 original RGB bad cells and
one extra failed discrimination test remain; the measured-LOD
reconstruction still violates the unchanged 2 LSB bound. Diagnostic
acceptance receipt was not emitted.

## Conclusion and custody

The independently queried LOD does **not** explain the original color
discrepancy. Its returned value closely matches the ideal derivative
calculation, and substituting it into the independent trilinear expectation
does not repair the strict gate. Neither the earlier post-hoc color fit nor
a particular backend interpolation/precision hypothesis is established as
actual mechanism. Preserve both failures; no tolerance, camera, pigment,
geometry or production shader change is justified by this result alone.

Raw evidence retained privately, including exact shader binaries in
generated headers, executable, both ordinary and diagnostic readbacks,
all stored mips, input stamps and complete run stdout/stderr. Full archive
stream and independent fresh extraction checked byte-for-byte and by mode
for all 51 logical members, archive SHA-256
`eca55b2ad378c7145c04f3da7196219c17516a0eceb822daef640f524890040e`,
manifest `617c3e5e51275ad3a884d67e060856f872251edd376dab31b461d9bc46c0555a`,
phase `5813a0e970574b814fa5fd27d35440d539e28626e4cc30d1a8549e5f0a68c7ba`.
Build log `1f50455071c45b053f3a61bfe86fd8e2a89c4666ddb5e92d8845f2c0668b69f7`,
verbose CTest `166e643ead86705bdb7c8310dee551329b4f9a4dbbc4fca504ce2405765f8ac3`,
JUnit `81b2837f513edd5d12324de07fa64efdedbaa61a51c12ebc7b535b87205c9ed6`;
native diagnostic child result
`f70e77eaa276afbc2b2e4d6d25ecd6c7f3d06e029af5c7440413ab4e35fff62e`.

No disk guard stop. Actual minima during test:
workspace 2297163776 bytes, temporary filesystem 521592832 bytes.
No additional GPU render was run after the failure.
