# Original character art research handoff (2026-12-27)
## Status and known recovery limits
The owner stopped ongoing research and explicitly requested a final master
handoff. This is a source/asset checkpoint, not a shipped character editor,
finished anime art or production/visual acceptance.

The remote native NPR checkpoint N130 (2327516d7022703961a99b81fe22ab5db9b4a10c)
was recovered from the existing repository. Its prior master ancestor was
33d82dab4d6eebedea848b4b09a3ec514fbd8c75. The preserved B25 cumulative source
archive was successfully applied to N130. Its SHA-256 is
763d95bc3dfa3c215e4638251fc92290d317d14b2c7bc81416469a0b49820199.
Cloud workspace reset erased later unpushed worktrees and Blender sources.
Post-B25 historical incremental work and the exact A30/A34/A35 original
binaries were **not** recovered as identical files. The owner rejected the
older B282 portrait; it is not a product-quality baseline.

The source scripts in this handoff reconstruct the selected original art
direction from the known artist controls and prior authoring operations.
The resulting Blender asset is a new recovery artifact, not a disguised
claim to the missing exact pre-reset binary. Original art: new head and
orbital topology, cartilage ears, broad hair plates, independent original
fixed UV pigment, white blouse, independent art light and actual
Blink/Smile shape keys. The user's private reference image and its pixels
are not included; the packed images are independently authored art.

## Deliverable
- [Editable reconstructed Blender source](../../native/authoring/character/assets/fate-original-recovered-art-study.blend)
- [Actual reconstructed neutral six-angle evidence](../npr/reports/art-recovery-2026-12-27/actual-reconstructed-views.jpg)
- [Actual reconstructed expression states](../npr/reports/art-recovery-2026-12-27/actual-reconstructed-expression-states.jpg)
- [Recovery and actual inspection receipt](../npr/reports/art-recovery-2026-12-27/recovery-receipt.json)

The static source is intentionally an authoring study; four independently
sculpted actual skin lids with 16 coordinated Original_Blink and two
Original_Smile channels are saved in the asset. Ten sampled combined
blink/smile states were evaluated on the actual reconstructed Blender
meshes. Seven actual rendered expression states are archived; the neutral
bust and all visible paint are original. These do not demonstrate a
production skeleton, real-time FPS, game runtime, artist acceptance or
shipping quality. Native full rebuild and hardware/physical regression
were **not rerun** after the cloud reset. Previously recorded N130
technical evidence remains historical evidence only. The later pre-reset
A35 actual 24-frame offline animation was shown to the owner before the
reset, but it is not claimed to be regenerated or included here.

## Reproduce the recovered art study (Blender 4.3, Python/Pillow/NumPy)
From the repository root, run these authoring scripts on a suitable cloud
Linux installation. The commands generate the asset from authored
controls; no external character asset or private reference is required.
Use a writable output directory (example below).

    mkdir -p /tmp/fate-recovered-art/{head,bust,expressions}
    python3 native/authoring/character/recover_original_art_pigments.py /tmp/fate-recovered-art/head
    blender -b -t 4 --python-exit-code 2 --python native/authoring/character/recover_reference_art_head.py -- /tmp/fate-recovered-art/head
    python3 native/authoring/character/recover_original_hair_pigments.py /tmp/fate-recovered-art/bust
    blender -b -t 4 --python-exit-code 2 --python native/authoring/character/recover_reference_art_bust.py -- /tmp/fate-recovered-art/head/recovered-original-head.blend /tmp/fate-recovered-art/bust /tmp/fate-recovered-art/bust
    blender -b -t 4 --python-exit-code 2 --python native/authoring/character/recover_reference_art_expressions.py -- /tmp/fate-recovered-art/bust/recovered-original-bust.blend /tmp/fate-recovered-art/expressions

The original Fate runtime and architecture remain in place. The recovered
art is not yet bound as a signed native runtime asset. This handoff is
deliberately limited to source and demonstrated recoverable components.
No further automated engineering or scheduled polling is left running.
