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

enum class NativeWindowPresentation { LinearScene, EncodedEditor };

constexpr std::uint32_t NativeWindowResetFlags(NativeWindowPresentation mode)
{
    // ImGui has already encoded its scene image, and ordinary UI colors are
    // already display values. Only direct scene draws need swap-chain transfer.
    return BGFX_RESET_VSYNC | (mode == NativeWindowPresentation::LinearScene ? BGFX_RESET_SRGB_BACKBUFFER : 0u);
}
constexpr bgfx::TextureFormat::Enum NativeWindowDepthFormat(bgfx::RendererType::Enum backend)
{
    return backend == bgfx::RendererType::Metal ? bgfx::TextureFormat::D32FS8 : bgfx::TextureFormat::D24S8;
}

void ResizeSwapChain(SDL_Window* window,const NativeWindowHandles& handles,int& width,int& height,
    NativeWindowPresentation mode);
