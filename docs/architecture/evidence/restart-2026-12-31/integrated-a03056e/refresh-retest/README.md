# Actual fixed substep character contact refresh: focused repair

Historical a030 two nested composition tests failed the exact second-tick
capsule-travel requirement even though Rust authorized OnEnter and the
first door transform/ray correctly showed an open panel. Actual diagnostic
blocked/open first rows were equal, and both second Z positions were
.9000000357627869. Jolt CharacterVirtual::ExtendedUpdate cancels velocity
against previous active steep contacts before updating the capsule's
geometry contacts. The changed static door transform does not itself
invalidate that cached contact.

The candidate refreshes both live virtual character contact sets exactly
once after a bound action callback actually changes a Door collider,
before the next fixed physics tick. Unchanged/no-action paths do not
perform this refresh; no editor/audio/render callbacks or global per-frame
contact reset added. The identical signed fixture was actually linked
from new physics_world, new world_kernel and new diagnostic test objects
with archived a030 immutable dependencies. Actual repaired test exited
0 with the original strict threshold unchanged: second open Z
.93666672706604, closed Z .9000000357627869, gain 36.6667mm (>15mm).
First rows remain exact; ray, recursive Advance rejection, and consumed
failure accumulator assertions passed. Repaired log SHA-256
`8034ba45197d736fd54c00c0eb5a00ede6c62d0d6fcc33cb6cfadf9e45fa6eee`.

The additional denied/no-op/batch comparison and failed-after-transform
negative tests are present in source; actual final driver retest pending
at this checkpoint. The old exact a030 failures are not retroactively
relabeled. Full native integrated build and Vulkan compose re-run remain
necessary.
