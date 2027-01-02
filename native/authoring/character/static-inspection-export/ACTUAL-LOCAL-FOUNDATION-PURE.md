# Local static export foundation: actual portable tests

Exact published source fe163ed75db85f17cb05b30b3b7eb528d82fa64b, tree 2911b94d669d240481b5daa466a66d19ccd766eb. Actual isolated execution of exact seven copied source/test files:

    PYTHONDONTWRITEBYTECODE=1 python -B -m unittest -v test_static_inspection_request test_static_inspection_export

**6/6 pass**, exit 0, 0.008 s. Raw actual log SHA256 ce11fa74ec90bfef25d0a8281bb4a2a1497c7e1209960c0887f403d29e84b61a; source SHA manifest 00ec559144fabd04ab9d009f22618d214ef2bf8eadbd4525ddbc52278db60930; exit record 9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa. All seven source hashes unchanged after the execution.

- test_schema_refusals: OK
- test_source_request_and_output: OK
- test_static_dependencies_and_sampling: OK
- test_refusals: OK
- test_seam_mirror: OK
- test_specific_geometry_and_crc: OK

These are pure abstract request/schema/ordinary file custody/live-cold value equality/static dependency and sampling-policy guards plus previous abstract serializer tests. They do not call the independent raw decoder, Blender or native loader. Cold actual synthetic FACE propagation and evaluated source validation, foreground operator and native render remain separate gates. No private data or source assets included.
