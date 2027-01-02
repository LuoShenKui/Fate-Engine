# Blender generic rig Plan Draft: actual selected-plan, stock export, cold review

Exact source 859313b441e4942c6de4cb6811541c418108eefb, tree
5fa91fa3841a27f928cc42245826780d5fa2b74d; Blender 4.3.2 Linux headless,
factory startup, disabled autoexec, one thread. Reuses existing generated
abstract four-owner **untextured V2** editable fixture; no actual human,
animal, user art or production rig. All 15 isolated Python source files
were rehashed unchanged after execution.

First invocation was a local materialization error: three old pure plan
tests passed, the old export-map module could not import the omitted
existing make_generic_multisurface_probe.py. Exit 1; no Blender ran.
A fresh exact-source isolation added the missing existing dependency
closure only. No code, validator, test expectation or fixture changed.
Corrected pure run 6/6 passed, outer actual runner exit 0.

Actual source creation, registered Blender selection operators, independent
saved-source recapture, foreign-weight refusal, stock exporter and
independent cold stage all exited 0; an intentionally stale digest exited
exactly 2, no output. Actual five explicit deform bone IDs, three complete
semantic branches and four mesh roles (Skin, independently rigid LeftEye,
RightEye, Wing) were confirmed from real active selections and actual
parent/vertex-group/material data. Incomplete IDs, incomplete descendants,
wrong active mesh owner and actual foreign source domain were refused with
their specific diagnostics. No screenshot or real GUI event was executed.
The source fixture was saved by the unchanged fixture creator; the draft
operators only wrote the separate plan artifact, never saved the source.

The selected plan was byte-identical to the independent old fixture plan.
Live capture, separate saved-source witness/map, existing stock stage
and cold agreed exactly. Actual source/capture and export: 10 GLB nodes,
one skin, four surfaces, 20 exported vertices, eight triangles and 24
matched indexed corners, strict raw comparison true. The stock exporter
logged its existing nonfatal armature-parent warnings and unavailable
optional Draco compression; actual uncompressed stock output still
passed all existing raw ownership/geometry/weight/rest/material gates.
The raw comparator's blender_verified:false is intentionally unchanged;
actual Blender operator/capture execution is independently evidenced by
the logs and typed receipts, not inferred from raw comparison alone.

The runner verified bounded exact owner-local source/draft/review/stage/cold
and log inventories unchanged, including final checks. The draft receipt
correctly says saved_source_verified:false; separate independent review
says true. All stageable/signed/native_verified/art_accepted flags remain
false. Nothing establishes native product admission, normal OS GUI/
physical device, character art quality or a humanoid rig.

Exact actual artifacts (technical fixture only):

| Artifact | SHA-256 |
|---|---|
| source-receipt.json | cd48e4707ac8fb32234f992aae06b8e0f7edce3e4262130fccb1ea60619ce640 |
| expected-plan.json | fb39879693a3b2d6e22236505ca205d0070cbf2d194ffbf40de4f31caaf16675 |
| selected-plan.json | fb39879693a3b2d6e22236505ca205d0070cbf2d194ffbf40de4f31caaf16675 |
| draft-receipt.json | 70b8ed013c97a8551e79b6cb3ed3acd9f7e299d4e73986ff05cf502ed4fa083e |
| saved-plan-review.json | e3add03e564b3aff0e7823e6dd71ea362ef7d234bbea4ad2e1a53e66b7e89e3d |
| stage-receipt.json | 34638c5efd2b2ec1860c426b24eb1a28a3a4ab3e3211a6d1ae4e52d5758dd2d1 |
| cold-receipt.json | 1a1205648031fe1a3a72948bf736333ed34b25bc892fede3dc31b7484513b09e |
| summary.json | b290f705b980a0c4ce807e5a56edb7164a7e261923970a46a93cda1cbc72443b |
| source .blend | d8e62368a7fe3071b617985af3d39ddf6d9205e1803055b28a5e4691affa511f |
| source witness | c0443e02392d90cc59ddfd11d132e95fb7571cdc63cc52e7252e8c5820157dee |
| source map | 36a20119f79e2f0bedd255ebe9ef04dcc30b97cadafae269b977a8c2bd9f7a08 |
| actual export map | ea52df377836d002299688f46607fc6fd37b6a8b6dfaec9807d4d6b3cbfdddd8 |
| stock GLB | 178fafc647ba48c734b70da9d7750909ab09cbd9b5bc3bee68ed3fe5e1cda257 |

Raw process logs retained in private local test evidence (public hashes only):

| Process | Exit | Raw log SHA-256 |
|---|---:|---|
| first-pure | 1 | c0d84cac222de3dc2375512f9c6f5ff6557706f930e80c7e4ce3200d0668d980 |
| pure | 0 | 17ab07d5c75cb9f173aac7e4020f7b04305d112bd1dfb986afa2d8e698d94584 |
| runner | 0 | d2ace0717cb11762a83f45a5c4e41c7d557932b926e013023bf93e96c0abda01 |
| create | 0 | 84e4a05db8d34f4c0f4ff7b3667af4b11877aadf635be9f370ff4261d28eec5b |
| operator | 0 | 8595a60875f53a3eff0f93a05672b8d767e52eae1f3de85579b36cdd0c18a668 |
| verify-saved | 0 | 1c53a2acc4c0f7d3fb80f89988cb1dab2af00b68e16b3791bb034766e17f5e44 |
| foreign | 0 | 55e000e7f53f22b1919fbdec62683ce5e17c3cf3a56f1188a9ba2f0a40bb68e3 |
| stale | 2 | 25003994e74b84514f5cd1351a4adb79125fe3f3abaf6f09aac31181a7a4f8aa |
| stage | 0 | ec08c88d62db54861a803913fd71757edc41990a086d9b0cd3ae4c53cf7430c9 |
| cold | 0 | 1f9caa6dbff6272ea4c49829c7a25d8fe915eb7d479b3a80b1ca96ff8115311c |

Path-free evidence aggregate SHA-256: a56cfa407cfa591002aef1663f7328694b0e83ad58f55dfd7492a4d52115cfd7. No .blend, GLB, source geometry, user reference or host paths are published.
