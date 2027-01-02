# Independent raw decoder: actual pure abstract tests

Exact published source 88a86f26ad22fd574fce695f961013d542cea664, tree 3270641e4a0ea974b267434b3dc4a246fa666274. Actual isolated exact eight-file run:

    PYTHONDONTWRITEBYTECODE=1 python -B -m unittest -v test_static_inspection_request test_static_inspection_export test_static_inspection_raw_check

**9/9 pass**, exit 0, 0.008 s. Raw log SHA256 51bd12b3d8bc02b8a2d813672c536cfd0e2a21871cee78f1842c687814c663f2; source manifest c9d12592b817a8c0e34d601b0b34c0b807e13d7cdc8cac41bd3f22489362ab5a; exit record 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa. All eight source hashes matched unchanged after execution.

Actual raw independent checker groups:

- test_actual_raw_oriented_corners: positive actual raw indexed 6/3/3 corners, 5/3/3 distinct indexed vertices, all three role attributes and PNG bytes.
- test_independent_attribute_and_color_refusals: re-pinned changed actual index (valid wrong index and out-of-range), position, normal and UV rejected; valid different original PNG byte/color input and changed encoded PNG rejected.
- test_raw_hash_and_malformed: wrong independently expected raw SHA, actual truncated or malformed raw header and re-pinned wrong role identity rejected.

Previous request and serializer six groups also passed unchanged (schema refusals, source/request/output, static dependency/sampling, serializer refusals, seam/mirror, geometry/CRC). No Blender/native, no actual human data, no private path or artifact bytes; this does not prove actual cold source export or foreground UI, nor any derived atlas or native render acceptance.
