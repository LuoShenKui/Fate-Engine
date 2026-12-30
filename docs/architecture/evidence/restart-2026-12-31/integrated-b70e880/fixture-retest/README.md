# Exact b70 failed-action fixture root cause and correction

These are targeted actual reruns using the **unchanged exact b70 production
player and native engine**. The historical integrated 52/54 failure remains
recorded. The one source change is the signed test fixture's second Door
hinge X, from 5.7 to 3.6m, to ensure the intentionally linked sibling door
can be interacted with at both actual player sample positions. No door
range/authorization/physics/legacy probe criteria are changed.

A source-matched native Jolt/Rust diagnostic replays the original and
corrected fixture. The actual player feet at frame12, frame36, frame62 are
exact. In the failing fixture enter is within 1.27453m and opens the side
door; leave is at 1.62093m (>1.5m), the ordinary interaction correctly
returns OnDenied/out_of_trigger, so the side door remains open. The legacy
smoke expects all sibling doors closed before its primary crossing and
rightly aborts. No measured player clipping or renderer/physics mismatch
is demonstrated before that abort. The apparent open-door probe error
was caused by the fixture's invalid expected interaction.

With the corrected hinge, actual sample distances are .997214 and 1.4133m.
The same permission/range logic permits both transitions; collider before/
after is 1→0/0→1, both doors are closed at frame62, primary jump/stop/
cross completes. Actual API-created and SDL/ImGui editor-authored exported
relocated package each pass 132 native Vulkan frames and emit exactly both
OnUsed edges. Separate actual locked and distant cases return OnDenied
with the original closed collider unchanged. Existing door-only and
unbound TriggerZone UI/native Jolt checkpoint tests also passed on exact
unchanged b70 archive. A new integrated full build remains pending.

Raw logs retained for all cases; the original 52/54 receipt is not
retroactively rewritten. No user-private visual data, no art acceptance.
