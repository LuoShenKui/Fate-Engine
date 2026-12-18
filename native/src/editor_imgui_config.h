#pragma once

// Use our own SDL3 and bgfx integration rather than bgfx's example hooks.
// Keep the stb implementations local to the Dear ImGui object files.
#define STBRP_STATIC
#define STBTT_STATIC
