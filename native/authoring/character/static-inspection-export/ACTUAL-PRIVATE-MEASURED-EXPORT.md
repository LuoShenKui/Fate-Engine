# Actual private measured static inspection export

Scope: a restricted standard-anatomy head/neck/shoulder inspection with separate original eye surfaces, not a rig, Creator asset, or accepted art. Source and asset bytes are retained privately. No coordinates, selection IDs, texture pixels, private paths or source assets are part of this report.

## Actual source and execution pins

- Serializer/helper source: `11693803c5c4ee43751483e7efb7fc79533e4af7` (tree `10c90dc6d749dc69bacd612597eaf9a6f56c4fe0`).
- Serializer SHA256 `95456ddbb28520ab5487bd0e38a97cbe0ac3aa9574c4381420f8c311d44d5594`; measured capture helper `82848e4cdcf3cc63a331f2265c5d0b41dfc5262a162feff1ff5cdb22b2aa830c`; independently source-reviewed private one-shot wrapper V2 `ff6ad2ecaf227568996acffa3ef348a6e339398cb1d6621869c91188111d9c55`.
- Exact original material-only Blender candidate SHA256 `ad5cf3b0fbf4e2019fb41ce8efcef28a9800f368cc4e21c6872b75ed535e05a5`; original material receipt `39c12b336759dd287be19549391d5a7c8164d667017cb15a6d6b2e2525f4c9c0`.
- Previously reviewed explicit L2 mask file SHA256 `3f738a729e4ea96dffcd6d5537d31f5a0ef6ec8c451fdb07bfd696ef29ff2394`; canonical mask `5ea258695f0b971852f93fe1a44225602175998d17a2bdb6f7148088a8e07077`; prior selection receipt `cbdd31333fe189c8fe70c62060d5dc660bccf6e80fdddf3e5a25e8a669dfda41`.
- Actual Blender 4.3.2, factory startup, background, disabled autoexec, one thread, 180 s timeout; independent cold open of pinned candidate; EXIT 0, wall 50.309 s. No save or render. Raw actual log SHA256 `a29b79596f1e507915f740ab50f41a69af8528c59714a95b893a46f4a7d4516d`; wall timing record `4961e71b6d930ba48aa50afef84ec8d7dd0360a5315434df3dc2c9944f4c71eb`; exit record `9a271f2a916b0b6ee6cecb2426f0b3206ef074578be55d9bc94f6f3fe3ab86aa`.

## Actual measured and emitted evidence

| Surface | Full evaluated source triangles | Explicit exported triangles | Actual decoded oriented corners | Actual unique indexed vertices |
|---|---:|---:|---:|---:|
| Skin | 338720 | 129440 | 388320 | 258880 |
| Left eye | 1088 | 1088 | 3264 | 2176 |
| Right eye | 1088 | 1088 | 3264 | 2176 |
| Total | 340896 | 131616 | 394848 | 263232 |

The full measured skin L2 corner digest `bb772ba4e50296545d9464df8f36b227c628a8cc75ca50ba177d468c53831a79` matches prior selection evidence. Both complete eye corner digests also matched: left `ba9e5ddc5b8773d4fa760c1a9ae0d37ae951337ab517aa912237b06940c366b7`, right `453a7390d1953f352721c6ed08f47013be74214842b0e9e281bfa6b7e1605204`. The actual source transforms were not mirrored. The previously explicit connected skin selection is used unchanged; no crop inference, boundary cap or topology edits.

Actual cold material topology and three assigned original packed sRGB PNGs checked against pinned local source bytes. The original skin PNG (88 bytes) SHA256 `02691b35cce5dbcbbaecb572c9064dfd4cbb35b940f5fb9780aee409484346c8`; left eye `69ab9b0b25a1df340b48242571ea823cce7f64460fef9f91cb0a6035d370f86f`; right eye `42f8a14e1d26a5700d0455f22c47fc0893cf36eb88fbcf45aa18d286dfa51b1f`. No regenerated or changed pigment.

The independently decoded **actual emitted disk** GLB and reopened canonical measured witness were byte-checked against the generated outputs. Actual raw JSON/BIN/accessor/index traversal checked all 394848 oriented corners, position/normal/UV equality after explicit native basis and UV conversion, one-to-one indexed source-corner identity including attribute seams, all emitted vertices consumed, exact role/material/image association and original packed PNG byte equality. All matched. Temporary body L2 evaluation restored to original level; all original pinned source/mask/material file bytes rechecked unchanged. The private exclusive output marker was written only after these checks.

| Private artifact (not published) | Bytes | SHA256 |
|---|---:|---|
| GLB | 10215880 | `05861b9a37863871af0ffaca042dca96f7a4b5d6e417b5a010bfde9e6b6961f2` |
| Measured canonical witness | 85548624 | `de5742dd93ee63938884739d79b4e1c6b7e397741fe30f552ca6a801214df7ea` |
| Actual receipt | 1824 | `14048664756dd397ccc2a89443daff8acf3486ff8a1bdd940f3d181c426f7e18` |

**Not yet verified:** native decoder acceptance, actual rendered appearance, independent cold native loading, human rig/weights, animation, Creator/Project admission, signed staging, device compatibility or art acceptance. Receipt records native_verified=false, stageable=false and art_accepted=false. No public asset transfer.
