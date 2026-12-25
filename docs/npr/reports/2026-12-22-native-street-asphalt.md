# Native authored street: continuous approach asphalt

## Scope and authoring

- Keep the authored Shino street as a normal native project. The center Street_2Lane asset, sidewalk rows, storefronts, player and camera settings, animation bindings, and signed character light profiles are unmodified.
- The approach GLB takes the embedded base-color PNG from the exact digest-pinned Quaternius Street_2Lane asset. The generated asset carries the existing CC0 provenance and attribution requirement. No new dependency or network asset is needed at runtime.
- The approach UVs repeat at three metres per tile, matching the center's phase at both junctions. The top triangles split along the original cross-road mirror axis (no overlapping faces or interior collider wall). The flat control has the same 352 approach triangles; only the paint differs. The authoring inspection compared 42 join corners and verified the exact embedded PNG bytes; foreign manifests and wrong source revisions were rejected.
- The previous flat generator's default result is byte-for-byte identical to its pre-change output. The added controls are explicit so earlier receipts remain reproducible.

## Reproduce

1. Run author_street_shop_rows.py on the same source with output paths flat and joined, using --flat-asphalt-control and --continuous-asphalt, respectively.
2. If reviewing the two-cheek bound Shino fixture, use author_shino_cheek_candidate.py on both projects with --side both --left-live-pitch.
3. Run verify_street_shop_rows.py RUNTIME FLAT_PROJECT JOINED_PROJECT OUTPUT --paint-only; repeat with --sprint. The harness rejects any camera or sole sample difference between the two paint variants, verifies full raw-frame hashes and assembles four synchronized views.
4. Check native player controls with the rebuilt authored project: V / RMB orbit, F6 Bishoujo, V / F7 four moods + base. Package and run independently with the source project offline. Do not treat virtual desktop or offscreen smoke as an art or target-hardware acceptance.

The approach remains an internal environment candidate. A unified pavement surface is not finished street art, independent next-rig art authoring, traversal outside the tested route, or a final visual sign-off.

## Evidence

- Linux Release executable 9edf880bbfb1883c04b75211a4b7bce78dfc63e174e17906dc8286224f58a832, World Kernel c09aeefe8fabdc0d895f87a724db7187ec06c2ccd384b433a5493c61980cad80.
- Both 168-frame runs (walking and sprint) compared against the flat control and delivered a 385.03° sweep, 96 hash-verified renders per variant and 77 camera updates during held poses. Camera, root, sole, grounding and cadence traces match exactly within each A/B pair. On four matched views the straight paint boundary seen on the old road is absent from the revised wide shots.
- Virtual Linux X11 native player: two-way V camera switch, RMB orbit, F6 to Bishoujo then all four character presets and base, all on the asphalt candidate. Authored project hashes unchanged. Virtual environment audio was unavailable and not accepted.
- Native editor Play passed from the same candidate and validated an unsaved placement followed by unchanged Recipe/undo. A relocated copy passed 27 file and closure checks, the Rust World Kernel and eight Vulkan frames with the staging source moved away.
