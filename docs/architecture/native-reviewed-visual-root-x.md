# Reviewed visual root lateral channel v1 (source checkpoint)

The original full-run artist study requires lateral model-space movement
as well as the existing vertical visual root. The verified actual root
and armature coordinate correspondence is documented in
[the unsigned review](../../native/authoring/character/keypose/full-run-study-v03/REVIEW_NATIVE_FULL_RUN.md).
This opt-in channel does not change Jolt/world positions, actor velocity,
root-motion ownership, old Move signing guard or existing projects.

The Project locomotion descriptor optionally carries
`reviewed_move_visual_root_x_curve` with version 1, exact existing Move
SHA and 17 periodic [phase, meters] keys matching the reviewed Y curve,
each magnitude ≤20mm. The loader rejects missing paired rolling sole
contracts, non-player/routed actor, missing calibrated stride, nonfixed
12Hz policy, malformed keys, wrong digest or phase mismatch. This
translates the sampled native pose matrices in local model X only;
existing Y sampling and blending remain separate. The old absent
optional field does not enter new arithmetic. Editor mutations that
would detach the signed Move or change the reviewed contract fail closed
or require explicit reconsideration.

Source includes actual signed Project positive/negative tests and
200-frame independently sampled Ozz matrix differential, requiring only
the explicit X translation and exact other channels/state. These are
not yet executed for this source. Full integrated compile, signed
parser, actual published 12Hz contact, Jolt, cloth, body and art review
remain required. No new gait is signed/admitted. The actual renderer
trace must expose both live and held authored root phases/displacements
for independent verification; no inference from physical actor motion.

The editor-only trace emits separate opt-in `ReviewedVisualRootContract`
and `ReviewedVisualRootPose` records without modifying original reviewed
sole JSON fields. Exact signed Move and both raw curves, final renderer
root and parent model matrices, root world matrix and actor model/feet
are published alongside actual shown phase and weight, publication,
discontinuity and hitstop. Both root and parent receive the same model
offset; parent-relative root should remain native rest identity, not
a second translation. Raw evidence is independent of expected X/Y
samples. Source only; another independent verifier and actual linked
native trace are required.
