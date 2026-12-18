#include "scene_viewport_target.h"

#include <array>
#include <cstdint>
#include <iostream>
#include <vector>

namespace
{
bool ReadColor(const SceneViewportTarget& target, std::uint32_t rgba)
{
    const auto readback = bgfx::createTexture2D(target.Width(), target.Height(), false, 1,
        bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    if (!bgfx::isValid(readback)) return false;
    auto pixels = std::vector<std::array<std::uint8_t, 4>>(
        static_cast<std::size_t>(target.Width()) * target.Height());
    bgfx::setViewFrameBuffer(0, target.Framebuffer());
    bgfx::setViewRect(0, 0, 0, target.Width(), target.Height());
    bgfx::setViewClear(0, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH, rgba);
    bgfx::touch(0);
    bgfx::blit(1, {.handle = readback}, {.handle = target.Color()});
    bgfx::frame();
    const auto ready = bgfx::read({.handle = readback}, pixels.data());
    if (ready == UINT32_MAX)
    {
        bgfx::destroy(readback);
        return false;
    }
    // bgfx owns the asynchronous write into this vector until the returned
    // frame is reached; run this graphics test under a process timeout.
    while (bgfx::frame() < ready) {}
    bgfx::destroy(readback);
    const std::array<std::uint8_t, 4> expected{
        static_cast<std::uint8_t>(rgba >> 24), static_cast<std::uint8_t>(rgba >> 16),
        static_cast<std::uint8_t>(rgba >> 8), static_cast<std::uint8_t>(rgba)};
    for (const auto& pixel : pixels)
    {
        if (pixel != expected) return false;
    }
    return true;
}

bool VerifyViewport()
{
    SceneViewportTarget target;
    if (bgfx::isValid(target.Color()) || !target.Resize(63, 21) || !ReadColor(target, 0x158671ff))
    {
        std::cerr << "first offscreen target did not render its full extent\n";
        return false;
    }
    const auto previous = target.Framebuffer();
    if (!target.Resize(63, 21) || target.Resize(0, 21) || target.Resize(UINT32_MAX, 21) ||
        target.Framebuffer().idx != previous.idx)
    {
        std::cerr << "unchanged or invalid resize replaced the target\n";
        return false;
    }
    if (!target.Resize(113, 43) || target.Width() != 113 || target.Height() != 43 ||
        target.Framebuffer().idx == previous.idx || !ReadColor(target, 0x782a43ff))
    {
        std::cerr << "resized offscreen target did not render its full extent\n";
        return false;
    }
    bgfx::resetView(0);
    return true;
}
}

int main()
{
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = 0;
    init.swapChain.height = 0;
    if (!bgfx::init(init))
    {
        std::cerr << "headless Vulkan could not initialize\n";
        return 1;
    }
    const auto ok = bgfx::getRendererType() == init.type && VerifyViewport();
    bgfx::shutdown();
    if (ok) std::cout << "Vulkan scene viewport framebuffer validated at 63x21 and 113x43\n";
    return ok ? 0 : 1;
}
