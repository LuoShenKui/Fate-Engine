# Independent optional visual root actual-presentation gate

The signed optional model-space lateral root profile is separate from the
existing reviewed rolling sole v1 trace. If X is absent, the existing sole
contract, parser, metrics and gate are unchanged; this separate diagnostic
requires no extra root rows. A no-X report does not claim visual-root or
sole acceptance.

The new verifier independently verifies exact Project/GLB/Move bytes
through the sole signature reader, validates the signed reviewed X profile
version, exact Move reference, 17 uniform common X/Y phase keys, bounded
±20mm X / existing ±250mm Y and periodic endpoints. It derives the unique
Fate_Root and its actual Fate_HeadRig_v01 parent and their model-space
bind transforms from the signed GLB hierarchy (scope: original verified
near-identity armature, not arbitrary imported rigs).

Actual editor-only family consists of one signed root contract and 168
ordered pose samples interleaved with the two actual foot rows. It compares
the root contract against signed source, independently checks actual 60Hz
display dt, 12Hz exposure clock (34 published / 134 held), exact selected live
phase+weight/state on publication, and unchanged exposed sample on held frames.
Actual turn-step, sprint and hitstop overlays are unsupported by this
specific diagnostic and fail closed. It independently interpolates the
signed X/Y curves by exposed Move sample and does not use raw emitter
sampled values to infer the expected root.

At each logical frame:
- actual final renderer model-space parent and root matrices must each
  equal their signed bind matrix plus the independently selected common X/Y
  translation; Z and orientation must remain intact. Thus parent-to-root
  local relationship remains intact, rather than faking local root movement.
- exact actor model must be a rigid yaw transform; its world translation
  must equal actual measured feet + signed character position, independent
  of the visual offset. The verified root world transform is
  actor model × actual root model matrix.
- held actual root matrices must remain the same; renderer pose revisions
  may still advance from other corrections.
- emitter's raw sampled values and actual matrices are separately observed.

Coordinate agreement uses 2 µm logging/reconstruction precision (matrix
component tolerance 2e-6). It does **not** change physical sole, cloth, skin
or artistic error limits. A complete actual measured matrix/physical
placement failure writes a failure receipt and returns nonzero; malformed,
missing, unsupported or inconsistent trace fails closed.

Run with the same actual native reviewed editor trace, on an explicitly
authorized signed input:
```sh
python3 native/authoring/character/verify_reviewed_visual_root.py \
  SIGNED_REVIEWED_PROJECT runtime.log new-root-receipt.json
```
Run the original rolling sole verifier separately without modification;
root success alone cannot admit the gait.

Initial actual CPU synthetic tests (not native rendering/motion):
```sh
python3 -B native/tests/native_reviewed_visual_root_verifier_test.py
python3 -B native/tests/native_reviewed_rolling_sole_verifier_test.py
```
Both exit 0, new root test log SHA256
`e213240f290f5a23d55f4b89a9dbf2644e6a93d05e62343250b79c5ffd6fa4ef`;
old sole log exact prior SHA
`6e7c630b4b7716877d0157cfaafd51d15b54fb7e4ee464dc021efe537257b285`.
Synthetic actual shape transforms with independent uniform-phase fixture
sampling pass; wrong root/parent/world matrix, visual translation leaking
into actor transform, forged expected sample/phase, timing/publication,
unsupported turn overlay, missing/extra root family, wrong source profile
and signed contract are rejected. No production or art approval.
