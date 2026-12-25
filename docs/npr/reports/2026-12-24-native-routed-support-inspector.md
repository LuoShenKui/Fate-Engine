# N81 — Native routed actor foot support authoring

## Intent and boundaries

Existing routed actor support is a signed scene/character contract. An artist can
now tune the stride and per-foot support phase and limits from the existing
native Scene Inspector, without hand-editing a descriptor or modifying a model.
No replacement physics engine, renderer, asset, route algorithm or project format
is introduced. The original signed asset, sole material, chain identities,
contact offsets, physical composition fields, pose rate, placement and route
remain fixed. The primary actor's authoring remains separate.

## Source and targeted runtime evidence

- The source edit uses the established NativeEditSession descriptor preflight
  and prepared scene adoption. It rejects unsaved Recipe edits, missing routed
  support, unchanged candidates, invalid scalar/phase inputs, altered chain or
  signed fields and candidates the original runtime cannot prepare.
- Actual registered authoring test exercises cold reopening, invalid stride and
  chain, deliberate renderer preflight rollback, restore, and exact unrelated
  parsed project fields. Official targeted run passed (15.66 seconds).
- Actual SDL/X11 editor: invalid stride 0.1 rejected; valid 1.5 saved, cold
  reopened, Play/Stop, and original 1.4 restored. Revised official compact
  1280x720 layout exposes the complete phase and slip labels; 1.45 saved,
  cold opened, restored 1.4. The 101 source files' hashes stayed unchanged
  after the complete cycle.
- Official Linux Release executable SHA-256:
  `29ec6af229d422bc807d6c1fd2424f9303bd3970a7be15289a6f86aac38388da`.
- Actual original combined project and separately signed upper-arm motion
  candidate both ran 168 native frames and reproduced all recorded dynamics
  and their twelve true 1280x720 RGBA captures exactly against their respective
  previous accepted baseline. Candidate raw capture SHA-256:
  `92b49dd197531e069d178f45885a45923054810e9b478e4da56028c7ad72d096`.
  The original project still does not select the optional arm candidate.

## Acceptance boundary

Targeted compilation, actual GUI, source asset preservation, and actual
native rendering checks are distinct. Full regression and independently
relocated bundle evidence are recorded separately when completed. Technical
acceptance of the UI and motion pipeline does not establish end-user
Japanese animation art approval, physical GPU performance, or shipping
platform compatibility.

## Formal regression and independent delivery

All 168 registered Linux Release CTest cases passed, zero failures and zero
skips, on the same executable above. The individual JUnit files and exact
registered-name queue were checked; these are per-test invocations, not
a claimed single uninterrupted CTest invocation.

The standalone selected candidate staged 56 verified entries. The original
source project directory was renamed away before the delivered binary's
`--check-bundle` and an actual 168-frame Vulkan recording. The checker verified
all 56 file hashes and the exact dependency closure. Both distinct real rigs,
root trajectories, NPC support, cloth, animation, camera, presentation,
hand/garment audit and all 12 actual RGBA capture hashes precisely reproduced
the selected candidate baseline. The RGBA stream SHA-256 is
`92b49dd197531e069d178f45885a45923054810e9b478e4da56028c7ad72d096`.
The independent archive SHA-256 is
`2d84bf5c74bab6856b0a515b609058f10e6d1956f2a61e18d98621a1a4658760`.
The original source directory was restored; after archiving, the staged
bundle checker and archive digest were independently repeated. No remote
push/merge; final art and physical hardware acceptance remain open.
