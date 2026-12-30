# Native Recipe TriggerZone → Door interaction

The existing Recipe workflow graph uses `params.event_links` with `from` and `to`
instance IDs (see `editor/app/src/workflow/graph-validation.ts`). Native implements
only an acyclic subset with explicit edge and action names:

```json
{
  "params": {
    "event_links": [
      {"from":"entry_zone","to":"side_door","event":"OnEnter","action":"Interact"},
      {"from":"entry_zone","to":"side_door","event":"OnLeave","action":"Interact"}
    ]
  }
}
```

The Door's existing signed Brick step must explicitly contain
`"instance_id":"side_door"`. Anonymous legacy Doors remain ordinary interactive
Doors but are not eligible targets; no ordinal guessing or silent ID rewrite.
All explicit Brick IDs must be unique. Source must be a signed TriggerZone,
target a signed Door, one action per edge, at most 128 links. Unsupported
actions, unknown endpoints, wrong types and any reverse/cyclic links are
rejected. The native Door Inspector can explicitly assign an anonymous Door's ID and
rename an unreferenced identified Door. Referenced IDs cannot be renamed until
the author removes their TriggerZone links. No ID is auto-assigned on open.
The native Trigger Inspector selects those explicit existing Door IDs.
Normal Apply/Undo/Redo/Save uses the same verified Recipe loader and atomic
save; no changes are made to either Brick manifest.

The Rust world config receives the resolved Door index, stable ID and exact
interaction center (closed hinge plus half width). The kernel samples actual
Jolt player feet, executes in fixed-sample/Recipe order, and invokes the existing
DoorBrick::interact method as player. It does not unlock, override state or
invent remote authorization. Disabled Door, locked Door and distance >1.5m all
deny via ordinary OnDenied; disabled zones publish no edges. Occupancy hold
publishes neither repeated edge nor action. Successful interactions toggle;
OnEnter/OnLeave is not an automatic open/close semantic. Native applies action
results using the existing Door collider, renderer, audio and use-feedback
path. For bound projects, PhysicsWorld calls the game-thread action callback
after each completed Jolt fixed update (up to four per host frame). It
synchronizes the authoritative Door collider before the next substep. If
an action actually changes a Door transform, refresh Jolt CharacterVirtual
contacts once against the final collider state before the following tick;
otherwise stale steep-surface contacts can cancel velocity even though an
updated narrow-phase ray sees the opened Door. No contact refresh is added
to the legacy/non-action path or for unchanged denied collider states. Action
presentation is queued until the physics batch completes, preserving ordering
without replaying intermediate collider poses; renderer/audio/title are never
called inside the Jolt callback. Recursive Advance is rejected; callback
failure stops catch-up after the already consumed fixed tick. Unbound projects
retain the original batch sampler and Door-only path.

Existing no-trigger snapshots stay v1; unbound TriggerZone snapshots stay v2;
bound snapshots are v3 with resolved link layout in each config. Layout hashes
and Rust restore validation reject altered binding/geometry. Cold restore
preserves occupancy and Door state without replaying a held action. Old kernels
cannot silently accept a new bound layout. This is not a general scripting
engine, NPC trigger system, arbitrary state mutation or visual acceptance.
