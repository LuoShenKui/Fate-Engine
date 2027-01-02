# Explicit authored face ownership: actual pure abstract tests

Exact published source b3116daba79220cce8714744ccfcf1cf32fad9d4, tree 199554e8377464e4338dde3b6198e0003a5f8f21. Actual isolated thirteen-file exact-source execution:

    PYTHONDONTWRITEBYTECODE=1 python -B -m unittest -v test_static_inspection_request test_static_inspection_export test_static_inspection_raw_check test_static_inspection_derived_atlas test_static_inspection_face_ownership

**13/13 pass**, exit 0, 0.554 s. Raw log SHA256 cd9a4877fabaf925b37a911e16775f07d7cd2cabe5541f443b2b89b36fb96478; thirteen-file source manifest f0bfa5627b39dacf891ae55a3520b845bb1f754fe6e4073c1ba2b9d1f76ce198; exit record 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa. All thirteen source hashes checked unchanged after execution.

- test_source_scalar_and_uv_split: OK. Actual abstract derived Skin scalar stream, four distinct source vertices mapped to five indexed vertices with equal scalar on each of the two UV-seam copies; independently decoded exact source scalar and preserved original BIN. No eye attribute. Wrong scalar on one UV split, wrong actual accessor count, default unmarked checker and explicitly combined atlas/ownership request rejected.
- test_table_refusals: OK. Actual missing, extra, duplicate/unordered source vertex, range/non-FLOAT32/boolean values, wrong mask/attribute and independently expected table hash refused.
- Previous eleven portable request, serializer, raw decoder and abstract neutral atlas groups all passed unchanged.

Pure abstract source/table and actual raw GLB byte validation only. The real Blender evaluated POINT field capture helper was not executed; no real artist field, native decoder/render, combined atlas/ownership, source paint, signed staging, rig, Project or art acceptance. No private data included.
