# D1 identical physical replay and seam localization
Actual unchanged Blender simulation replay pattern SHA
4d82bc00a1ef16e1e62e94a9701b40944162f0f732a45245c2ef44ce4bfa3716
and complete 60-frame/ten-sample receipt SHA
fc6e1e3aa79608881d9ef223b0e1635fb828f4db2429dd6fc9c78631ceda3882
byte-identical to initial rejected simulation. New diagnostic stores actual
final split vertex deltas and seam gap per exact source C vertex, panel
names / split source IDs, pin weights and neighboring metric seam lengths.

Worst final gap source330 (split414 CollarFacing /344 Torso.Front),
two pin0.65 independent target positions, initial1.266mm ->6.557mm.
Both mixed anchored / unpinned shoulders source270/290 have gaps3.2–3.6mm.
Unpinned sleeve/gusset source187/190/170 gaps around3mm; local flat
pattern paired edge mismatches up to1.50–1.65mm. 15/100 seam pairs exceed
strict 2mm; 93 source matched edges max flat mismatch1.953mm.
This supports a measured pattern/constraint correction: one common
structural seam anchor per actual original source vertex using existing
max pin weight, same sewn 2D edge physical length targets with bounded
planar correction and no orientation flips. Preserve 30N sewing force,
self/body collision, 2mm closure. No actual correction result claimed
here, original simulation rejected, no static/dynamic/native/art approval.
