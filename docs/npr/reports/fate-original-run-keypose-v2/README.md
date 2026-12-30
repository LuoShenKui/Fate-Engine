# Original Fate Move, deliberate anime run keypose V2 (provisional)

This is a real art-directed pose candidate, not a new renderer or replacement skeleton and not the earlier single-half-cycle technical 7cb582b5 candidate. The source script uses installed Fate Motion (Fate Authoring 0.3.0) actual pose editing operators on the existing original rig, and exports unsigned original-clock motion. All 8 distinct artist exposures are deliberately assigned alternating left/right contact, passing, recovery and toe-off direction targets; terminal exposure copies the starting artist offsets. The visual A/B gate uses actual neutral Blender B05 skin with common front/profile cameras, not B25 physical garment output. Nothing is signed or visually accepted here.

## Measured

Arm/contralateral foot fore-aft opposition correlation +0.306 → −0.988 across 8 exposures; actual elbow bend 11.9–35.9° → 51.8–73.2°; mean absolute lateral hand landmark 0.449 → 0.336m; forward spine-to-head lean 0° → 8.78–10.80°. Bilateral upper arm, elbow, fingers, torso/head now key both half-cycles. Exact 17×24Hz native clock, .6666666455566883s, and six protected leg tracks preserved; original protected foot landmarks 0 displacement at all exposures. Existing C++ original motion guard passed nine negatives. 12fps is artist exposure, not native hardware FPS.

## Honest artistic boundary

V1's direct compact runner arm target failed at 145.25° local elbow offset, above existing bounded 90°. V2 shortest-path forearm swing targets still required 99.63–141.34° relative to existing backward-flexed baseline, so all 16 requested elbow changes were explicitly capped at 85°. No threshold or runtime guard lowered. The result reads more coherent from both angles, but side resembles a brisk walk and hands look like flat trays rather than relaxed running fists; wrists remain unsupported and inherit forearm roll. `Fate_Hand.L/R` wrist, neck, root, pelvis, Thumb2, lower limbs, translations and scale are not valid edited original-guard tracks. Making the intended runner poses credible requires a separately reviewed anatomical elbow baseline and an explicit wrist/forearm twist policy with real skin and garment contact gates (not silently raising current bound), plus stronger lower-body art handled in a future reviewed original motion contract. B05's inherited detached jacket/collar/hair geometry is visibly broken and unrelated to this pose pass. V2 therefore remains a provisional diagnostic candidate, **not production animation approved**. Asset/QA can independently stage and test actual native candidate without replacing baseline or prior diagnostic.

## Reproduce deterministically

Use actual authorized B05 original working `.blend`, exact native B25 rig GLB and original unsigned Move baseline with digests in receipt; enable Fate Authoring 0.3 in isolated Blender 4.3.2. `artist-keypose-recipe.json` records only authored local quaternion deltas and intent table, source baseline SHA and candidate SHA, not original model/motion/image data.

```sh
blender -b ORIGINAL.blend --python-exit-code 1 --python author_run_keyposes.py -- ORIGINAL.glb BASELINE.motion.json NEW_OUTPUT
# Fast source-only replay; omit actual A/B images from replay, original baked candidate still exact:
blender -b ORIGINAL.blend --python-exit-code 1 --python author_run_keyposes.py -- ORIGINAL.glb BASELINE.motion.json NEW_REPLAY_OUTPUT --replay-only
native_original_motion_guard_proof NEW_OUTPUT/motion-draft/baseline.motion.json NEW_OUTPUT/motion-draft/candidate.motion.json
```

Private renders, editable original rig draft and source/candidate motion JSON are not included. Receipt hashes identify actual captures; source and delta recipe allow reconstruction from the authorized archives. Guard acceptance alone is not Jolt physical or visual acceptance.
