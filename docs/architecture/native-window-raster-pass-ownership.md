# Native window supersample pass ownership

This is a bounded correction of the original BGFX SceneRenderer,
not an implementation of the full target [Render Graph](../RenderGraph.md)
DAG compiler, a new renderer or a new shader stack. The target contract
requires declared pass dependencies and resource lifetimes. Existing
native NPR still uses bounded hard-depth/stencil, actor-owned reveal,
scene and actor cast shadow caches, ordered stereo and 2x linear resolve.

## Concrete reachable conflict (source proof)

Before this correction, the original `SceneRenderer::Submit` runtime
window supersample path called the public `SubmitViewport` with
`window_supersample_target_`, then `ResolveScene` to the backbuffer.
The public viewport fixed slots were hard depth 2, color 3 and resolve
4, with shared `character_occlusion_`/paired depth resources.
`SubmitViewport` sets the view framebuffer and rectangle, then
queues draws; `ResolveScene` samples the returned borrowed color.

The original `native_session.cpp` doorless requested-smoke condition
(`preview_probe`, including a windowed `--smoke-project`) creates
`preview_surface`. Its frame loop called `renderer->Submit(...,
!headless_smoke)` and subsequently `SubmitViewport(*preview_surface,
...)` before its one `bgfx::frame()`. A signed runtime-supersampled
1x style can therefore queue both the window raster and the ordinary
offscreen diagnostic in the same graphics frame using view 3 and
different framebuffer dimensions/owners. The signed original F02
Classic and Bishoujo fixtures both opt into runtime supersampling;
this is a real reachable sequence, not an assertion that an old
hardware/window artifact has already been measured.

Pinned BGFX source confirms why this is not two independent passes:
`src/bgfx_p.h` `setViewFrameBuffer` writes one `m_view[id]` state;
`src/bgfx.cpp` frame submission copies one final state per used view
ID; `src/renderer_vk.cpp` selects `_render->view(view)`'s framebuffer
when processing draw items. The second assignment changes the view
state of the earlier queued raster draw too. A resolve may therefore
sample the wrong/unrendered window image. The earlier public
`SubmitResolvedViewport` also accepted the same object as both
raster and output, permitting resize/destruction of its borrowed
source after queueing.

Headless stage review, ordinary viewport-only and ordinary window
non-supersampled one-route captures are not this specific collision.
Do not infer a new runtime visual failure from source-only evidence.

## Bounded native pass schedule

One explicit table `native_npr_pass_schedule.h` names the existing
and newly reserved slots. The original ordinary window (0,1),
ordinary editor/diagnostic viewport (2,3,4), comparison UI (5),
probe/readback (6,7), stereo (8–12), actor pair (13–15), additional
actor depths (17–20) and shadow slots (29–31) remain at their previous
numbers. Slots 21/24/22/23 are explicitly dedicated to runtime
window 2x primary hard depth / peer hard depth / raster / resolve.
They use their own framebuffer and two independent depth targets;
they never borrow the ordinary viewport depths. The table inserts
that sequence before the existing comparison UI, retains shadow-first,
legacy non-window order, and prior owned-peer-before-owner-color
and per-eye hard-depth dependencies. Unsupported slot capacity
rejects dedicated raster before queueing; legacy normal window
fallback remains. BGFX's existing sequential scene subpasses and
disjoint outline/bangs owner stencil masks are unchanged.

The original renderer now uses `SubmitWindowRasterViewport` for
the actual runtime window raster owner and then resolves via view
23; ordinary viewport 3 and resolve 4 are untouched. No animation,
physics, actor publication, authoring UI, material or shader changes.
Runtime Audition's snapshot of actual published pose is retained.
Public resolved viewport rejects identical raster/output object
before either allocation or any submission. It resolves only into
an explicitly separately owned target.

This does not permit arbitrary same-route multi-submission or
resource aliasing; one target per declared route in a graphics frame
is still the caller contract. No claim of general RenderGraph
resource lifetime compiler, custom post-processing integration,
hardware acceptance or FPS.

## Actual focused CPU test and native GPU regression

Actual standalone C++20 schedule test passed all supported cap
permutations 1–64, owned/nonowned route checks, unique IDs, shadow
ordering, old non-window order, window raster/resolve-before-UI,
owned mono and stereo peer depths-before-color, and disjoint window
and ordinary viewport routes. Registered ordinary CTest
`fate_native_npr_pass_schedule`.

Opt-in actual native graphics regression
`fate_native_vulkan_window_view_ownership` uses configured signed
F02 1x runtime-supersampled fixture and optionally existing signed
owned dual fixture. It captures an actual dedicated 2x window
raster and an ordinary 1x viewport independently, with distinct
sizes and view transforms. The dedicated raster must also exactly
match the prior ordinary viewport's isolated actual 2x producer at
the same camera/pose/style, preventing a consistently wrong new
route from passing the same-frame comparison. Then queues both separately owned
targets in one graphics frame, in both submission orders, tests
their actual raw readback images are independently byte-exact to
their isolated controls, confirms shadow cache state unchanged,
and checks alias refusal does not change existing framebuffer handle,
color handle, dimensions or actual retained pixels. The signed
input is read-only. Reports actual face-layer capability per fixture,
not a claim of appearance or all-material coverage.

This actual GPU regression and the new compiled native route are
pending next immutable integrated build; no duplicate renderer build
or hardware GPU claim. Prior integrated NPR stage output and
stereo/occluder actual gates remain separately required.
