# Native reusable TriggerZone Brick

The original `fate.trigger_zone.basic` manifest (0.1.0) and existing Rust
TriggerZoneBrick are retained. Native Recipe now binds the signed package
to a concrete axis-aligned volume and stable instance ID. Previously the
native loader could read a non-door package with empty parameters, but
the live Rust World Kernel instantiated only doors.

A Recipe step uses the existing locked Brick selector plus the following
native binding (meters):

```json
{
  "brick": "trigger_zone",
  "instance_id": "arrival_platform",
  "position_meters": [5.25, 0.5, 1.0],
  "half_extents_meters": [0.4, 1.0, 0.35],
  "params": {"enabled": true}
}
```

Project-wide trigger instance IDs are unique, lowercase ASCII/digit/_/-,
1–64 characters, and the current engine admits at most 64 zones with an
authored player spawn. Positions are finite and bounded to ±100 km; each
half extent is 0.05–1000 m. The signed package provides the enabled default
and requires valid bounds and initially unoccupied state. Runtime-owned
`occupied` and static `has_bounds` are not authored overrides. Unsupported,
ambiguous, unsigned or incompatible payloads fail through the existing lock
and Project loading gates.

## Runtime contract

The fixed Jolt simulation publishes actual player **feet**, not camera,
render pose or untrusted input intent, once per completed tick. Catch-up
frames batch up to four measured points in chronological order. No trigger
requests occur in scenes without zones. The existing Rust kernel owns the
axis-aligned volume test (inclusive faces), enabled state and edge detection.
For each sample, trigger instances are processed in Recipe order; holding
occupancy emits nothing. Enter and leave both emit the existing
`OnStateChanged` Brick event with occupied=true/false; the reply additionally
identifies the instance ID and sample index. The native session currently
publishes these edge results in its runtime event trace.

This is one player's sampled feet proximity, not swept continuous-volume
collision, skeletal collider overlap, arbitrary actor membership or an
action/script language. A disabled zone stays unoccupied. No visual volume,
NPC activation, trigger-to-action binding or editor creation/inspector UI
is introduced by this native primitive.

## Persistence

Door-only runtime snapshot format v1 and existing native save layout bytes
are preserved. When triggers are present, Rust snapshot v2 adds the ordered
trigger layout and state. Native World Save also binds exact instance IDs,
positions, extents and enabled defaults into the existing layout hash.
Restore rejects any different config, ID/order, schema version, malformed
state, or incompatible layout before applying either door or trigger state.
A restored occupied zone does not repeat its enter event on the next
identical physical sample. Runtime saved player position remains in the
existing PlayerCheckpoint mechanism.

## Acceptance gates

- Rust unit: two simultaneous ordered zone transitions, repeated hold,
  disabled zone, malformed/duplicate configuration and exact cold snapshot.
  Door-only snapshot v1 stays byte-compatible with the old kernel.
- `fate_native_trigger_zone_compose`: existing signed navigation scene and
  Door Brick with two authored TriggerZone instances; actual Jolt fixed
  samples through live Rust, unchanged door state, save/load occupied and
  leave without duplication, changed layout rejection.
- `fate_native_vulkan_trigger_zone_compose` when the Vulkan offscreen gate
  is enabled: same authored scene runs through the actual shipping player;
  records exactly the two enters and two leaves while the original door,
  physics and graphics smoke remains in force. The fixture is also staged
  with the unchanged Brick closure packager and relocated; the canonical
  packaged player must emit the same ordered edges.

All source and test receipts are distinct from any visual/artistic
acceptance or claim of a full general gameplay scripting system.
