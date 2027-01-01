# Exact original physical fixture restoration after cloud reset

On 2027-01-01 the previous temporary cloud workspace was unavailable. The
private owner-original technical physical fixture was reconstructed from its
existing authorized archives through the checked-in actual DCC and native
Cook workflow; no alternative actor or scene was substituted. The original
N130 scene bundle is an input, not the final signed character Project.

## Actual restoration

- B25 recovered full catalog archive SHA-256:
  `d797756a40cca56f80696a5d449d85f27a79efe88aac53f4e7fac23a05d7b4db`
- N130 B2 source-hidden NativeBundle archive SHA-256:
  `7e954b164c9a4b66ebde4e0a587a2be8d52a62c07d8ac7e5a19934b3576d681e`
- Existing `recover_original_physical_template.py` EXIT0; its actual
  recovery receipt SHA-256 `5f234c564f37e382462672817baad2f4e5ef030dd8b673df32693f45a79d5a11`.
  All 46 recovered dependency files (28,293,973 bytes) independently hashed
  exact; historical standard template Project
  `8f3dd444a0dd81fabb98ae482856447095bb3ec0575dbc35bd0ffd0b66752c40`,
  original historical actor GLB `f00f14308bc02bf7640dcd1cba3369457b0bbb964d5d88312bd5d15d785422f1`,
  common environment GLB `db257512c1ed55bc52ed059205ffca58901a0fa20d080dd4bd6a296d6d4b8c9b`.
- Actual installed Blender 4.3.2, two-thread headless generation through the
  checked-in head/body/outfit/appearance scripts, explicit UV-bearing
  six-vertex mock fixture and `bind_original_dcc_head.py`: all EXIT0.
  Painted B05 original GLB is exactly
  `06c52a3e2d1ead930b97fb41c3508bb45aa5d24d10f0a0e600b3bf9a8ab74c76`,
  matching its prior test pin. Bridged GLB is exactly
  `7ab06cbdf76d95139f6e6dfef1620ea193b90f9c766c30226f9d64e8770e68e4`.
  `stage_original_dcc_physical_source.py` EXIT0; editable signed Project
  `99a03ba41cc30e85a0a929986919c286c2bceac86bb93c2d2d76a4e233a67eda`.
- Actual source-built Release target `fate_native_original_dcc_physical_cook_test`
  compiled/linked on cloud Linux with CMake 4.5.1, Ninja
  1.13.0.git.kitware.jobserver-pipe-1, GNU C++14.2.0 (Debian 14.2.0-19).
  Executable SHA-256 `be0a5a59bfb5098dd68480d4b3c73e334512c351f8396c7004833b8ec2a8e0f9`.
  Actual Cook/loader/driver source SHA-256 values below match committed
  source at `db6d77550039352df98b8fb5f83d7d0c47343446` (also unchanged
  from restored source `3b62eb32a3d966a944e35bb60726dcb7d05598f9`).
- Actual native Cook and independent file-access closure verifier EXIT0.
  Cold Project reload; signed Idle/Move/Air motion bytes, WalkSupport, 12Hz
  displayed cadence and Jolt garment role retained. New six-vertex v3 head
  twelve mixed expression states exact, 17 moved vertex samples. Actual
  native guard read 46 closure-only files, disallowing paths outside the
  restored Project. No historical native executable was used for this Cook.

## Exact restored final Project

| Artifact | SHA-256 |
| --- | --- |
| Signed cooked Project | `78dd7d43f9802c26ae850b7ea2eae686f974192b00f320e75324dfe5bf25cdd6` |
| Cooked character GLB | `b7dadcf02a7a91860bc2f12f80352b33201560869dbb77fa572037c4cc40b4a4` |
| Signed character material profile | `6b393dac930d3b86cbc80b54ac0e4a3c2286cdc0ecea2f3c0425751ad30f760f` |
| Cooked character manifest | `0657c9421fb8012a28e62484c6d481c03bf9d430b2f11594dd9565ed517c3a10` |
| Native Cook receipt | `9d0cae4b684219b8a50cb75ed064d7b1a0e15177cea4cb40cb573592758c8370` |
| Whole 48-file directory manifest | `77bf151dbf83bf8a3a1525a7e4dbf1350675af17ea311ea5cd16d625d6d0f409` |

The final directory contains exactly 48 files (27,699,182 bytes), with all
42 common historical input files byte-exact. Independent QA rehashed the
46 recovered historical inputs, the restored 48-file inventory and actual
Cook output and confirmed the prior complete directory manifest byte equality.
The canonical directory digest is SHA-256 of UTF-8 JSON of the exact
relative POSIX-path-to-SHA-256 map, sorted keys, compact separators, no
newline. It equals the previously recorded exact manifest in
[`cpu-frame-coordinator-4b8c37f-actual/README.md`](../cpu-frame-coordinator-4b8c37f-actual/README.md#exact-proof-hashes),
not just a matching Project filename or character digest.

## Actual source and log digests

| Record | SHA-256 |
| --- | --- |
| `native_recipe_save.cpp` | `bebda73ef65b21d646312add30cacf08b0f78fbc2c841a418a3a6e3668947ea9` |
| `native_project.cpp` | `b7145b0fcb1d3a71fd1ed20a268d3d0b922a8766d9ba997afed02e6c94336fa9` |
| `native_original_dcc_physical_cook_test.cpp` | `7d015fb77c61999adef7ff7c07e06b4fadf7bd8af0147b78562990ed485f9e83` |
| Native configure log | `4f1f4ca98420377a0f5258aadd90d2e636bc3505e9f6588bcf32b1422c70c130` |
| Native Cook build log | `63432ab9f7abcf53d5cb62c5679491dda4d18ebc35d5227349032cd708a44a71` |
| Actual original appearance regeneration log | `bded25ecef5b3419d84968c534aac352f44f88578b0cd6691dddb83dc7587bdd` |
| Actual independent head bridge log | `f6cd0f155d16eaf656c25a2cd13ad45ac132100ed72c15ea01aba7c9767214a3` |
| Actual editable source stage log | `a9d2c1826ff7bbed82f56cae6b02837e460ddeff2a8565d534aacdcdb376743f` |
| Actual original native Cook log | `ba278c3e7b5eed9a145f12383df4c6b7875c7464fc2726f7a0433c58d7b3663a` |
| Actual guarded native closure log | `b5351fa58da840f5b7b91a327b145b94d593256b1e808b590a6521367727ab93` |

Reproduction remains the source workflow in
[`DCC_PHYSICAL_RECOVERY.md`](../../../native/authoring/character/DCC_PHYSICAL_RECOVERY.md).
This report establishes exact recoverability and real native Cook/closure,
not a new rendering, Jolt dynamic solve, performance test, accepted character
art or production game admission. The technical six-vertex head is not an
artist-approved mature anime model. No private original assets, executable,
absolute source location, or screenshot is added to Git.
