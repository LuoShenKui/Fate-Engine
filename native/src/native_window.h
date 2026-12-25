#pragma once

#include <bgfx/bgfx.h>
#include <cstdint>

struct SDL_Window;

struct NativeWindowHandles
{
    void* native_window = nullptr;
    void* native_display = nullptr;
    bgfx::NativeWindowHandleType::Enum handle_type = bgfx::NativeWindowHandleType::Default;
};

bool GetNativeWindowHandles(SDL_Window* window, NativeWindowHandles& handles);
bgfx::RendererType::Enum GetRequestedRenderer();

// Scene presentation reserves view 0 for an optional hardware depth prepass.
inline constexpr bgfx::ViewId NativeWindowOccluderView = 0;
inline constexpr bgfx::ViewId NativeWindowSceneView = 1;

enum class NativeWindowPresentation { LinearScene, EncodedEditor };

constexpr std::uint32_t NativeWindowSwapChainFlags(NativeWindowPresentation mode)
{
    // ImGui has already encoded its scene image, and ordinary UI colors are
    // already display values. Only direct scene draws need swap-chain transfer.
    // With an explicit SwapChain, bgfx reset accepts only global flags.
    // Passing sRGB as a reset flag silently loses transfer on window resize.
    return mode == NativeWindowPresentation::LinearScene ? BGFX_SWAP_CHAIN_SRGB_BACKBUFFER : 0u;
}
inline constexpr auto NativeWindowResetFlags = BGFX_RESET_VSYNC;

constexpr bgfx::TextureFormat::Enum NativeWindowDepthFormat(bgfx::RendererType::Enum backend)
{
    return backend == bgfx::RendererType::Metal ? bgfx::TextureFormat::D32FS8 : bgfx::TextureFormat::D24S8;
}

void ResizeSwapChain(SDL_Window* window,const NativeWindowHandles& handles,int& width,int& height,
    NativeWindowPresentation mode);
