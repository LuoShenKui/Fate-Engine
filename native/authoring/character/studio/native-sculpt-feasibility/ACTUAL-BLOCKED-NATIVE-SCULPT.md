# Native Blender brush interaction feasibility — actual blocked execution

One bounded isolated cloud trial, not a character asset. The runner uses
existing Xorg dummy display :77, Xauthority cookie, **no TCP**, actual
native Blender GUI, native Sculpt Mode and native Draw brush on a single
neutral synthetic sphere. An external libX11/libXtst event driver verifies
the exact Blender window title and dimensions before native pointer press/
drag/release or Ctrl-Z/Ctrl-Shift-Z. Source scripts compare actual mesh point
and topology digests, save actual native editable mesh only on full pass,
and verify cold reopen. No procedural vertex edits as substitute for the
brush, no artist source file, no new packages.

Actual first trial exited 1 at Xorg startup, before Blender ever ran. Both
local and unix display listener transports failed. No stale display :77
socket or lock existed. Independent local-only diagnostic
(created private temporary path, attempted UNIX domain socket bind, cleaned
up without persistent socket) returned PermissionError [Errno 1]
Operation not permitted. This is an environment restriction, not
evidence of broken Blender Sculpt Mode or art capability. No bypass,
privilege escalation, TCP display listener or additional attempt. Xorg
exited and no native Blender process was started; resources released.

Exact staged scripts and actual sanitized startup logs are retained.
Original log hashes are recorded in actual-blocker-receipt.json; host name
is anonymized in public log copies. No Xauthority credentials included.
No brush, vertex differences, screenshot, undo, redo, saved sculpt or
cold-open success occurred. The code is a planned trial, NOT a passed
Blender GUI fixture. Only the syntax of the prepared code was verified.

Next genuine path requires a permitted interactive native graphical cloud
environment, or an artist-provided editable original continuous head/
neck/shoulder sculpture in the already prepared guided Blender workfile.
Do not use background generated geometry as a claimed interactive
sculpting result.

Publication replaces the private workspace path in runner with explicit `FATE_WORKSPACE_DIR` (defaults to the source working directory). Original attempted runner SHA-256 `f384f01c3edd7e181274f77446f26acc93b0a74a9a00af4af56b55f88f0e3374`. The runner was not re-executed. A separate root authorized local-only socket capability check also returned PermissionError [Errno 1] at socket creation; no connection, server or Blender launch occurred.
