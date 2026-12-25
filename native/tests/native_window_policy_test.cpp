#include "native_window.h"
#include <iostream>

static_assert(NativeWindowResetFlags == BGFX_RESET_VSYNC);
static_assert((NativeWindowResetFlags & BGFX_SWAP_CHAIN_SRGB_BACKBUFFER) == 0);
static_assert(NativeWindowSwapChainFlags(NativeWindowPresentation::LinearScene) == BGFX_SWAP_CHAIN_SRGB_BACKBUFFER);
static_assert(NativeWindowSwapChainFlags(NativeWindowPresentation::EncodedEditor) == 0);
static_assert(NativeWindowDepthFormat(bgfx::RendererType::Metal) == bgfx::TextureFormat::D32FS8);
static_assert(NativeWindowDepthFormat(bgfx::RendererType::Vulkan) == bgfx::TextureFormat::D24S8);
static_assert(NativeWindowDepthFormat(bgfx::RendererType::Direct3D12) == bgfx::TextureFormat::D24S8);

int main()
{
    std::cout << "Runtime requests hardware sRGB; encoded editor does not. Both resize through the same presentation/depth recipe.\n";
}
