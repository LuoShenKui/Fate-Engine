# Native editor and shipping player boundary

Fate now builds two entry executables against the same native Project loader,
Flecs session, bgfx scene renderer, Ozz, Jolt and Rust World Kernel:

- `fate_native_room` is the existing editor and engineering entry. Its editor
  Play path, ImGui workspace, authoring libraries, diagnostics and original
  launch options remain available.
- `fate_native_player` compiles the same game/session sources with
  `FATE_NATIVE_PLAYER`, without `FATE_NATIVE_EDITOR`, look-review capture,
  editor entry/Play or the editor's comparison-corner UI. The existing F10
  runtime comparison shortcut is not an authoring operation and remains in
  the session. It links the existing scene renderer rather than a copy or
  replacement renderer.

The player accepts signed Project view/check/world/smoke requests or a
portable bundle next to its canonical packaged executable. Launch without a
Project or bundle fails closed. Editor commands, standalone arbitrary GLB
inspection/viewing, look capture and engineering save-check commands are
rejected before opening authoring inputs or writing outputs. Game/world
persistence is separate from Project/Recipe authoring, and remains in the
world runtime; this is not a claim that the process is an OS-level sandbox.

`EditorExport` requires the player companion, staging tool and world kernel
beside the editor. It does not fall back to the editor binary if the
player is absent. The existing bundler copies exactly the player bytes to
`bin/fate_native_room[.exe]` for compatibility with existing portable launch
and integrity verification. The packaged name does not re-enable editor
commands. Existing legacy bundles created before this change are not
retroactively stripped; export them anew to receive the player.

The configure-time closure guard runs against the actual player target
(after all platform-dependent links exist), forbids the authoring, editor
workspace/input/renderer and ImGui targets, and rejects accidental copying
of their source implementations. The existing editor target preserves its
authoring/UI dependency chain and gains an explicit player build dependency.

Regression gates:

- `fate_native_player_project`, `fate_native_player_world`: signed project
  and live Rust Kernel verification.
- `fate_native_player_boundary`: rejected editor/look/GLB/save-check paths,
  no writes from rejection, no-project error, exact player bytes in a
  relocated portable bundle and integrity receipt.
- `fate_native_player_headless` (Vulkan offscreen option): actual gameplay
  runtime graphics smoke.
- `fate_native_editor_export`: existing saved/stale/invalid project
  scenarios, exact player digest after export/relocation and mandatory
  player companion (no legacy runtime fallback).

Real binary link and symbol checks are distinct from the graph proof; run
`nm -C --defined-only fate_native_player` on Linux to inspect the absence of
editor symbols. Linux software Vulkan is not physical device, Windows or
Metal acceptance.
