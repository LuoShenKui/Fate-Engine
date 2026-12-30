# Motion marks and actor exposure: staged repair

The fragment bodies were checked with the adjacent C++ scalar/vector arithmetic harness, using pinned `ed61d1e` fragments as the baseline. The current source conforms to actor exposure RGB, without changing alpha. The old implementation has a nonzero pigment/coverage negative control at black exposure. The harness is not shaderc, bgfx, or a rasterizer. Native shader compile and Vulkan pixel regression remain pending. No visual acceptance of animation/FX is claimed.

Run from the repository root with `python3 docs/npr/reports/render-restart-2026-12-31/verify_effect_arithmetic.py .` (the pinned baseline commit must be present locally).
