# NPR-03 secondary motion: native integration contract

The artist-authored VRM 0.x spring data is preserved by the existing native
character importer. Import does not enable simulation. The initial solver needs
explicitly chosen root nodes and accepts non-overlapping linear chains with no
custom center, with collision spheres attached to non-simulated nodes. A
terminal child supplies a geometric endpoint. This is not a general VRM 0.x/1.0
compatibility claim.

The CPU component takes animated glTF-column-major matrices in one coordinate
space at 60 Hz and makes a separate presentation-pose buffer. It preserves the
bone segment lengths and changes only the selected chains. Invalid rig binding
does not replace the last good binding. An impossible per-tick collision
keeps that link on the current animated pose and increments diagnostics rather
than retaining stale motion or silently violating the length constraint.

## Verification and remaining integration

| Gate | Current native evidence | Remaining |
| --- | --- | --- |
| Authored data | Native importer reads actual Shino VRM: 17 groups, 23 roots and 28 spheres; old glTF and invalid metadata covered. | VRM 1.0, authored center and branching chain support are not implemented. |
| CPU simulation | Unit tests cover replay, segment length, gravity, collision and reset. The unmodified Shino rig has 21 explicitly selected hair/skirt roots and 54 solved links; in a synthetic translated pose sequence, both hair and skirt react, unrelated joints are unchanged, and the held-presentation fixture publishes 12 times across 60 ticks. | Connect to native scene and editor animation clocks; no visual acceptance yet. |
| Render integration | No new renderer path should be introduced. | Apply composed skeletal/secondary pose in one publish call on exposure; color, eye/stencil and outline must share it. Keep world placement, camera and physics independent. Verify run→stop and camera orbit against the real existing scene. |
| Authoring and packaging | No implicit rig activation or filename matching in production. Test-only Shino selection is by known asset labels. | Store explicit root names, validate against the pinned character digest; editor selects and saves roots, runtime reset on project change/teleport, packaged result matches scene preview. |

Do not mark the NPR-03 visual gate from the CPU tests. The player and camera
telemetry must remain unchanged across A/B, while affected vertices change on
exposures and remain stable between them at a fixed camera. A moving camera must
still update on every display frame.

## Runtime placement and abrupt stops

The native locomotion path passes the same actor origin/yaw already used by
the renderer to the spring clock. Stored tip positions are rebased into the
current actor model frame, so world translation/turning carries inertia
without moving the base skeleton twice. The fixed 60 Hz ticks interpolate
between observed root placements; camera rotation is never an input.
Checkpoint restore and discontinuous displacements over three metres reset
the history. Test deterministic synthetic translations, yaw and a hard stop
without relying on hand-authored spring animation. The runtime world-space
path still needs native scene/visual acceptance and does not replace a
game-specific artist tune.
