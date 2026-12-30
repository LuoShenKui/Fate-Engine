# Reviewed native root identity: source and decoded-pose boundary

**Decision:** retain the strict absolute identity rejection for the decoded
presented pose. Keep the exact signed bind identity check and the separately
verified strict same-clip baseline-relative `2e-6` comparison. Do not modify
runtime or acceptance thresholds merely to turn the absolute result green.

## Actual evidence

The exact V03 original technical full-run candidate has explicit identity
rotation keys for `Fate_Root` at all 17 original key times. Its actual direct
parent `Fate_HeadRig_v01` has no authored rotation track; both signed native
bind model matrices are exact identity. The unchanged old Idle/Air clips
also have no root or armature authored rotation. Original rig and actual
source-coordinate proof map DCC +X/+Z/-Y to native +X/+Y/+Z.

The actual independently decoded original no-X old Move probe on immutable
d43e777 linked production project/motion archives measured:

- 99 standalone Idle/Move/Air samples: same root and parent basis throughout.
- Parent absolute basis difference from identity `4.316522608860396e-5`;
  root `8.633231482235715e-5`.
- 200 actual 60Hz old no-X and old X/Y-overlay samples each: basis difference
  between paths exactly zero, translation error zero, independently sampled
  basis relative deviation at most `1.4551915228366852e-11`.
- All 168 actual submitted overlay rows match that independently decoded
  no-X basis within `1.4551915228366852e-11`. The absolute presented
  identity test remained rejected, separately from the genuine old overlay
  vertical foot-contact failure.

Independent same-candidate native baseline (candidate Move sampled first,
no rendered trace input) repeats these values with all 17 actual candidate
identity keys explicitly validated. 99 standalone and 200+200 no-X/X
samples; difference between X and no-X bases zero and model X/Y translation
error zero. The original absolute decoded rejection is retained.

Provenance, digests only (private matrices/captures are not published):
- Source original V03 runtime: `dbabec4cea551e50a7d29c105ddcf6d2d99102c7b3b78356c97e2fb9b4129cf9`.
- Old reviewed original Project: `2dc102f405cdc6ba480d167972505c70108daf4fc3443933f5df44c9b1b4d5aa`.
- Old Move: `82b8daba5b256f128bb49fb47ecfe0e660ec0368d13f253d8aae872d67365a64`.
- Exact approved private technical Project: `d8b35576453b8bf083f17dec372026dcd234ed4088667c1e542027ba49f874e7`.
- Exact private unsigned Move draft: `dde578faadef802b79caa4b3878d2efa54e604fcd33ed7dc304195daf89ff6e9`.
- Old independent actual baseline receipt: `72332870ca19c1d33c51af5b7d550c7f59c55a89d5b1296b6d81337061327a58`.
- New same-clip independent receipt: `8884750334afd986424f8b7527a45d3d7e00f7f5ab91647de53706872c90e5ab`.

## Root cause and correct architectural boundary

The pinned Ozz animation builder compresses the three smallest quaternion
components using 15-bit quantization over a symmetric range with odd
`32767` intervals. Exact zero maps to the midpoint between integer
quantization levels, then decompresses around `sqrt(2)/(2*32767)`.
An identity rotation therefore produces model-basis off-diagonal errors
around twice that component; an identity parent + child hierarchy composes
the small error. These are observable even when no X/Y curve contributes,
and are not authored root movement.

Pinned implementation provenance:
- `src/animation/offline/animation_builder.cc` SHA
  `377c1987c1bef51fc284866dc6c8f8ec8dc5435b59e4072a50fbb62d10307edd`;
- `src/animation/runtime/sampling_job.cc` SHA
  `8d9b7f8e92df0a04a5fff88c3ce4d0160f8e8a037d3f64be8b87e984346b9062`;
- `src/animation/runtime/animation_keyframe.h` SHA
  `57b8d19276b7d271eab8bf2e97f952dfbfd3b120182a5fd5b844db4593db7861`.

Existing `AnimationPose::SampleWeighted` samples local SoA transforms, blends
them against the rest pose, then executes LocalToModel. Overwriting root or
parent **model-space matrices** in `NativeCharacterMotion::CopyWorldPose`
would leave descendants inconsistent. It would also erase deliberate
animation if applied generically. Authored visual X/Y root offsets are model
translations applied after sampling; those are not rotation quantization and
must remain exact source-owned curves. Physics/controller root travel is
separate.

## If exact identity is a future product requirement

Do not silently snap arbitrary root or parent transforms, infer behavior
from a visual-root curve, or reuse this old baseline for another rig. A
separately reviewed opt-in would need:

1. Explicit signed/versioned named local identity policy, exact rig/Move
   provenance and unique parent relation. Source bind rotation must be exact
   identity. Explicit rotation tracks must be finite exact identity at *all*
   keys. A missing track cannot be assumed authored identity; a separate
   explicit bind-only policy must verify the actual native identity bind.
2. Validate every contributing animation layer, transition, rest fallback
   and optional turn/additional layer. An intentional nonidentity or
   unverified contribution forbids exact-identity substitution.
3. If implemented, restore only validated constant identity local quaternion
   lanes at sample/blend boundary and before LocalToModel when every active
   contributor is proven identity. Preserve sampled local translations/scales,
   authored X/Y curve values and model/world orientation. Leave legacy
   projects without opt-in byte-exact.
4. Actual lower-body/render/cloth/physics regression and intentional-rotation
   negatives. Removing a small root quantization correction changes descendant
   model matrices, so prior tight foot guarantees cannot be assumed.

This is a possible future contract, not code or approval. Existing
absolute rejection and independently provenance-bound relative comparison
retain their separate scopes; neither is visual or product/gait admission.
