# N89/N90 — Programmable artist material groups

## Design

The existing host-neutral Anime Ramp contract selects exact semantic/region
overrides, then same-semantic fallback, then default. Built-in regions
Face, Line and Accessory previously exhausted the authored options.
An artist could not assign an independent illustrated color ramp to a
dark fabric while leaving a white shirt, hair or another character alone.

The bounded explicit `Artist.<name>` namespace preserves the original
semantic and all old region behavior. Its ASCII name starts with a letter,
then at most 23 ASCII letters, digits, underscore or hyphen. The full
region is at most 31 characters; case matters and path separators, whitespace,
Unicode aliases, empty names and excessive length are rejected.
Only explicit group names are new; existing arbitrary material labels
still use the original fallback when no matching override exists.
No new shader, physics or scene system is introduced.

The host-neutral Ramp and Lighting schemas were updated together; the
original Unity shared key parser and tests now recognize the same grammar
in source. Native C++ parser, material loader and actual compiled target
were verified. The Unity adapter is not claimed compiled or rendered in
this cloud Linux batch. Shared Python Ramp (8 legacy checks plus 8 artist
cases) and Lighting (19 legacy checks plus 8 artist cases) passed.
The native new dedicated test checks exact binding, same-semantic and
general fallback, and nine malformed/duplicate cases. Actual signed
malformed character slot was refused by the original native project
validator. The N89 Release binary SHA-256 was
`57781489bf9341866b196782f6a64f81fa446ad1f45a99bb636ab4c47a4753fc`.

## Actual signed garment candidate

The original Shino skirt slot alone is assigned `Artist.DarkFabric`.
The original source material profile, other slots, texture, alpha, motion,
and all other project fields are untouched. The original Bishoujo
Fidelity/Ramp stays intact; separate signed variants append one three-band
override. A tag-only variant tests semantic fallback without a matching
artist override; a ramp-only variant tests no effect without a bound
artist region. The subtle and graphic variants share the exact same
material assignment; their individual palette ramps differ.

Five actual original-native sequences of 168 frames and 12 actual
1280x720 RGBA samples each were verified (840 frames, 60 true hashes).
The new baseline reproduced the prior N81 image SHA exactly; both
negative controls were also pixel-identical. Both positive variants
changed actual rendered pixels with equal framebuffer alpha, identical
character/NPC dynamics, support, pose, camera, cloth and contact records.
No physical root, Jolt 120 Hz precision or original exposure cadence changed.
The inspected graphic variant makes the dark navy skirt pleats easier
to distinguish; it remains an optional technical art candidate, not
an artist/product sign-off. Actual evidence archive SHA-256:
`843e402f7bc2db26f4d99e61215437b87d9d4f684541d7bcf3a099fff2aacb7f`.

The full mood sequence, native Inspector authoring, whole regression and
independent package are separately gated.

## Actual exposure and sprint composition

The initial 87-frame control recording was interrupted when the cloud
command session ended. Its partial raw SHA and frame hashes were
archived; it is not counted as a completed run. Repeated the incomplete
control with the identical official N89 binary. Both actual original and
graphic candidate then produced all 168/168 native 960x540 captures
with individual SHA verification, sprint/stop and six authored mood
states plus restored default. All primary/NPC motion, foot support,
cloth, camera, expressions, cadence and mood state records were exact.
In both runs all 24 fully dark frames have RGB exactly zero. Sampled
alpha is exact. The selected visible dark fabric at sunny, dusk,
overcast, dramatic, moonlit and reset states retains its character
exposure response. No artificial glow or scene-wide recoloring was
introduced. The two raw stream digests are
`3226e7518bf190967edbb5206fb261985b4423a37c6b8b25898758af6d7b4dcf`
and `5ef14640881d5e196da5a86b8ad05ce0adaf4c5ecbbc231c7ea92033bdda60d8`.
Actual image pairs sent for review. Final artistic and hardware approval
remain independent.

## N90: original native Editor authoring

The existing signed material revision transaction now permits assigning
or clearing a named artist region on a slot with an explicit committed
region. Built-in Face/Line/Accessory and non-artist legacy slots are
protected from reassignment in this control. The revision only modifies
the selected material's region value, retaining all its other fields,
every other slot, the source profile, texture, alpha, rig and semantic.
Unchanged proposals, invalid names, unknown slots, built-in regions
and deliberate prepared-renderer failure are rejected without altering
the descriptor or leaving a revision. The existing real Shino authoring
test verifies the new descriptor and JSON diff, cold reload, and exact
restored material SHA.

The original native Inspector's existing character-material popup
contains the new artist group field, exact matching/fallback indication
and explicit separate apply operation. First actual native SDL/X11
window save/cold reopen/Play/Stop/clear passed; however the empty
semantic default text was ambiguous and the disabled invalid-input
state lacked a direct explanation. The official final UI widens the
entry, labels the empty default and displays a red invalid-name message.

Final native Linux Release executable SHA-256:
`13dd8d17a3196a718d37ad253aa5804c473e09d6b9ae197a6ce6b37458e05e02`.
Both registered targeted tests passed (2/2, 7.09s). Actual final SDL/X11
1280x720 workflow: invalid path syntax visibly rejected and disk remains
unchanged; signed skirt region saved, cold-opened with exact artist
Ramp match, real Play enters original two-role street with actual Jolt
garment, Esc/Stop returns to editor, clear/save/cold reopen preserves
the original material profile SHA
`06a62bf020d9b953b63179d68ca45e9d39ff559578a718c7ef4dc8ed8607b27f`.
The actual selected GUI material revision SHA is
`8e373ddcf4349530415040ac117b28e41c680b0cac269ad04deedb5f263c60d3`.
All 120 source project files were byte-exact after the authoring cycle.
The GUI-selected descriptor was preserved separately for actual package
closure verification. This is cloud software Vulkan/X11, no physical
hardware or audio-device acceptance. Full registered regression and
the source-hidden independent package are the next separate gates.

## Final formal acceptance (2026-12-24 06:31 CST)

- Linux Release, same official runtime SHA-256
  `13dd8d17a3196a718d37ad253aa5804c473e09d6b9ae197a6ce6b37458e05e02`.
  All 169 registered CTest names independently completed with matching JUnit:
  169 passed, zero failures/skips. Per-test receipts were retained to allow
  exact resumption across execution interruptions; this is not described as
  a single uninterrupted CTest invocation.
- Signed standalone source-hidden package ran 168 moving frames with two
  distinct actual character rigs; all dynamics and 12 raw RGBA captures
  exactly matched the approved N89 graphic candidate. Aggregate image SHA
  `387f01bbe29681f0741466a264cf45ebc7bc77c6a73563649bd2b18e8c5efd63`.
- Independent archive SHA-256
  `7e828340b49874b9240acb61f63c7a93d52c396ec307ac00b04ebfac9e57c04f`,
  76,462,223 bytes, archived separately. Original source restored.
- Technical acceptance only; artist final approval, physical Windows/Metal
  GPU acceptance and steady hardware 60 FPS remain open.
