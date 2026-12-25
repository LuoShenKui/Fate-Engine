# Visual swing-leg arc, post-support presentation candidate

The actual ordinary-run pose exposed a high-knee silhouette (right thigh
85.35° in native frame 115), even after geometric garment clearance was
technically successful. Two reversible motion-key edits lowered or
partially lowered the thigh but altered the existing planted-foot
support output, up to 55.82 mm. Both are rejected for this reason;
unchanged gait flags and physical root do not prove unchanged stance.

The optional `move_visual_swing_arc` locomotion setting is explicitly
presentation-only and requires prior authored exposure cadence and
valid direct support chains. The runtime starts from the existing
post-support displayed skeleton, modifies only the unprotected swing
thigh subtree using a smooth flexion compression, preserves the other
leg's actual support/release state, root, movement, action clock and
all non-leg matrices. The normal sprint/air/teleport paths retain
their own authored posing. The previous art correction is held until
the next authored exposure unless protecting a support leg requires
a reset. The plain comparison maintains the canonical art state in
parallel but never draws it.

Every proposed rotation is validated against the existing authored VRM
spring contact bound; partial retreat (75/50/25%) or unmodified pose
is preferred over a collision regression. The diagnostic reports
correction, retreat and explicit support protection. The existing
garment surface solver remains responsible for actual mesh contact.

Actual CPU review of the prior 168 submitted native poses with the
real NativeCharacterSpringPose contact guard: target frame115
85.35°→61.93°, 50 affected frames, every protected support subtree
byte-identical, worst spring residual identical to original 0.344mm,
zero held correction angle changes after preserving the stop exposure.
A synthetic native unit also checks disjoint chains, lengths, root,
neutral pose, held reuse and retreat/rejection. This is not yet the
new GPU-rendered result, full regression, visual sign-off, or hardware
performance proof. Use the original street scene and signed motion
bindings unchanged for the actual A/B.
