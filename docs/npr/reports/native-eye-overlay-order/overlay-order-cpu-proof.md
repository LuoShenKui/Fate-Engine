# Native actor-local overlay bucket ordering CPU helper

Scope: add independent native/npr header + pure C++20 test only. Not yet wired into CharacterGpu, no signed material schema/loader/editor changes, no render or visual claim. No shared build mutation.

Actual interface: explicit unique actor-local draw identity, optional finite depth, optional ASCII named group plus integer rank 0–15. Complete group must contain at least two draws, no duplicate rank; each draw unique, input capped at 4096 to align native primitive limit. Returns absent on invalid contract, no partial result. Distinct material-to-draw adaptation, material eligibility, actual signature authority, and scope of a filtered Reveal subset remain separate integration responsibilities. Rank is not a depth/shadow/stencil override. No actor is stored by helper: call separately per actor.

Bucket depth is overflow-safe midpoint of current member-center depth range; ordinary singleton preserves prior finite descending depth order. Stable first bucket occurrence breaks ties, stable internal rank controls each group's contiguous order. Hash maps are lookup only, never iteration-order dependent. This is not exact per-fragment/OIT transparency. Keep existing hard depth and role guards unchanged during any future adapter.

## Actual cloud focused proof

Compiler g++ Debian 14.2.0-19 14.2.0. Command in isolated source directory:
    TMPDIR="$PWD/tmp" g++ -std=c++20 -O2 -Wall -Wextra -Wpedantic -Werror -I native/src native/tests/native_npr_overlay_order_test.cpp -o tmp/native_overlay_order_test
    tmp/native_overlay_order_test

Actual compile+link EXIT0, no diagnostics. Actual test EXIT0:
    Native actor overlay-order CPU proof: 312 checks, eight yaw cases, 5 actual synthetic centroid reversals; legacy tie permutations, actor/group isolation and fail-closed negatives PASS. No renderer integration.

Coverage: 256 independently shuffled ordinary tie/depth cases exact legacy; eight synthetic yaw positions with five actual centroid reversals; explicit group contiguous independent of view, ordinary relative order unchanged; repeated replay; actor calls with repeated group and slot names independently ordered; extreme finite values +/-FLT_MAX and signed zero; malformed/missing group, rank, depth; duplicate group rank and duplicate draw identities; singleton/incomplete groups; native draw cap 4096 exact, over cap rejected. Actual synthetic tests, no actual alpha pixel or occlusion evidence.

Source SHA:
- native/src/native_npr_overlay_order.h 94cec367255ba57517148f82adf9675bbbe421609a07813ac5b0cb175047851f
- native/tests/native_npr_overlay_order_test.cpp fb6bc35c033ecba307b07b0fe9a55c41eeb25a0be51b8863688153ce8a4eb693
- standalone test binary (not included) c6a715dc361a3b4826d76f88c0ae58667c785e95bd93ce6a04c8ab5d4e8e6f99
- actual test stdout c27862c5af3180b3d9d0b5dd3c8a32dd7c857a1350cab9e809d3d510399b5d85
- empty compiler diagnostics e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855

New-file patch actual git apply --check PASS on existing integration worktree; no mutation. No CMake target change to avoid simultaneous build integration. Future parent pin may register this independent CPU test. Native blend integration and actual 360/stereo/peer hard-depth visual acceptance are still unimplemented and unverified.

Parent integration registers the isolated CTest target in CMake; actual full CMake build is pending, the standalone exact-source compile/test above remains the only new execution claim.
