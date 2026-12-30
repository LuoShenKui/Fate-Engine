# Viewport depth owner teardown — bounded follow-up
Source review found that the existing SceneRenderer destructor reset viewport
depth view 2 only when the ordinary mono depth framebuffer was allocated.
The owned-pair mono path instead binds that exact global bgfx view to its
separate `owned_pair_primary_depth_`, without ordinary depth allocation.
A pair-only renderer could leave view 2 pointing at its destroyed framebuffer.
Reset this view when either actual owning target was allocated; no reset for
unrelated dedicated raster/stereo/global owners was added. This assumes the
existing sequential graphics owner contract: complete submitted graphics
frames before destroying the owner. It is not a cross-renderer simultaneous
submission or global RenderGraph refactor.

The tagged optional window-owner test now repeats actual pair-only and mono
renderer construction/destruction with the exact existing signed technical
compatibility input (separate runtime instances in a private diagnostic;
no new model or signed Project). Each requires actual nonempty positive reveal
pixels, exact A restoration and visible peer placement response; recreated
pair and mono output must independently match their previous actual pixel
buffers exactly. No same-frame owner destruction, raw private assets or
artist acceptance. This is a real sequential lifecycle integration guard,
not direct introspection of bgfx's private global framebuffer pointer; the
source condition is the direct dangling-state fix.

The same-frame separate raster producer test also tracks peer-shadow cache
builds; if the selected signed Fidelity explicitly enables nonzero scene and
actor shadows, active corresponding scene/actor maps with nonzero build
counts are required rather than permitting equal missing-shadows images.
It proves independent native raster surfaces and alias refusal, not final
window backbuffer composition or production art. Actual integrated
compilation and GPU execution still pending.
