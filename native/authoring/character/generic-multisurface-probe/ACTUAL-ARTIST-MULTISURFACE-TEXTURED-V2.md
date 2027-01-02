# Actual local textured multisurface review (second trial)

Exact tested source commit `69fc266f5f5aa3387af2ecdb033878e0aed9a8ab`,
tree `966ba467f28b37d070a897058f4663ceaa02d8c4`. Actual Blender
4.3.2 (binary SHA-256 `0dfe9af0f3e67643ecf15327fa5e14e7315f61d1a81afdcafe76a71b1918e2b4`),
factory/background/no-autoexec, single thread and bounded subprocesses.

The preceding failed first trial is retained separately. This retry ran in
fresh private output using the same already accepted neutral abstract source.
Pure regression/texture/pose/map/raw tests passed 28/28 (0.198s).
The separate actual old neutral cold reader exited 0 (1.952s), returning its
original stock GLB digest and byte-identical cold receipt
`c92de2a1ab7eac7b1bc6c553d9b4c674ae14c38c6c427918779deaa4b9cf3c59`.
The new textured fixture runner exited 0 (17.943s), including ten actual
Blender child invocations: create, stock stage, independent cold, six
negative source fixtures and one stale-source refusal.

The stock exporter actually produced precisely the previously emitted
7424-byte GLB again. In the immediate post-export recapture every one of the
four named TEX_IMAGE nodes had exactly the known boolean property
`used:true`. The strict pre-export capture and strict recapture after
reopening the very same saved source (in the disposable stage process)
had no such properties; the measured geometry/pigment/map remained exact.
A separate cold process independently matched the complete source and raw
stock proof. No GLB metadata or bytes were repaired or rewritten. The
actual strict source capture and raw comparison are separate checks.

The four real abstract material owners, one skin, ten nodes, 20 exported
vertices, eight triangles and all 24 oriented corners matched the independent
source witness, including the actual exported-index-to-source map. All four
distinct independently packed RGB8 PNGs were found byte-exact in the original
stock GLB, at views 6/13/19/25 with texture and image indices 0/1/2/3.
PNG sizes in Skin/LeftEye/RightEye/Wing order were 109/110/109/109 bytes.
Actual sampler semantics were repeat S/T (10497), linear magnification
(9729) and linear mipmap-linear minification (9987) for all four. These
are encoded source/container semantics, not a native mip or sampling test.

Actual negatives each exited 2 and left no accepted output: incompatible
sampler, muted node, changed implicit mapping, unsupported graph, alpha
factors, unpacked image and stale source pin. The runner checked exact
diagnostics and unchanged source/stage inventory. All 184 prior evidence
manifest entries rehashed successfully (including the first mixed trial).
No prior artifacts or original saved source were modified.

## Exact actual output SHA-256

- Saved new source: `981b8b7313783f0edd3808a289897362c0dbc09e8999de0a317f99335895ce02`
- Explicit plan: `03e7182f82b8153b1dea2e338e075c6d1eb3055f3b7c51f3e879d220daaed637`
- Stock GLB: `98012aa94ee9ded70e487b0a0a21ee463be95a1f94f83aaa25f95ec1948f04f6`
- Source witness: `d7d2d378ff51b7c8cfec48207fe4fb69b16509e867ba3402b5695b22251f1f43`
- Source map: `d1c3ae9460634963885b80b0a49bb34f0f9861d41f268681e704e397b2fc49a1`
- Pigment witness: `53fa9722b9116d4610bebb7cfa8549da41291ad8ecac024fddd7ae352ac3e679`
- Actual export map: `623f07cdaa86789c0dce91e7b52fd1945d4156e9cd4fe500597977314a9b2196`
- Stage receipt: `9292e4f36b12bdbeb4f737ed21f0ad916b15f8e1715edf4715c6b78281144d27`
- Independent cold receipt: `585d934fa2cda3042c85286e51230e8d00ed00bc88fa16d251a9079409c22f63`
- Actual summary: `ed0a49c0e26d660674043abace07dd9f1706ccaaca07e8b336a22e85e52acbd9`
- Raw unit log: `1c39169995847779ec47aaebfd892db7c027985fb13338c6096f229ed39e5684`
- Raw stock stage log: `626a85400af36c78a07a82c89c145047b919736fa82765e400e60a3b88c5e007`
- Raw cold log: `387a9b2c366f0e8e3e8acbdf2519fd289248362d36718fefa26b872278682b51`
- Raw runner log: `5ae87a2b36053ebe89644611d8461b810aeca5410a78c508222b985b200ccf01`

Only local unsigned DCC/stock raw authority is established. The receipt
remains nonstageable, unsigned, native-unverified and art-unaccepted.
No native importer/texture decoder, GPU, Creator/Player, signed runtime,
human model, animation or production art acceptance occurred in this trial.
