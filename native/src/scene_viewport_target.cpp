#include "scene_viewport_target.h"

#include <limits>
#include <initializer_list>

SceneViewportTarget::~SceneViewportTarget()
{
    if (bgfx::isValid(framebuffer_)) bgfx::destroy(framebuffer_);
}

bool SceneViewportTarget::Resize(std::uint32_t width, std::uint32_t height, bool prefer_stencil)
{
    const auto limit = bgfx::getCaps()->limits.maxTextureSize;
    if (width == 0 || height == 0 || width > limit || height > limit ||
        width > std::numeric_limits<std::uint16_t>::max() ||
        height > std::numeric_limits<std::uint16_t>::max())
    {
        return false;
    }
    if (width == width_ && height == height_ && requested_stencil_ == prefer_stencil)
    {
        return true;
    }

    const auto w = static_cast<std::uint16_t>(width);
    const auto h = static_cast<std::uint16_t>(height);
    auto depth_format = bgfx::TextureFormat::D32F;
    if (prefer_stencil)
    {
        for (const auto format : {bgfx::TextureFormat::D32FS8,bgfx::TextureFormat::D24S8})
            if (bgfx::isTextureValid(0,false,1,format,BGFX_TEXTURE_RT))
            {
                depth_format = format;
                break;
            }
    }
    const bgfx::TextureHandle attachments[]{
        bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8, BGFX_TEXTURE_RT),
        bgfx::createTexture2D(w, h, false, 1, depth_format, BGFX_TEXTURE_RT)
    };
    const auto replacement = bgfx::isValid(attachments[0]) && bgfx::isValid(attachments[1])
        ? bgfx::createFrameBuffer(2, attachments, true)
        : bgfx::FrameBufferHandle BGFX_INVALID_HANDLE;
    if (!bgfx::isValid(replacement))
    {
        for (const auto attachment : attachments)
        {
            if (bgfx::isValid(attachment)) bgfx::destroy(attachment);
        }
        return false;
    }

    if (bgfx::isValid(framebuffer_)) bgfx::destroy(framebuffer_);
    framebuffer_ = replacement;
    width_ = w;
    height_ = h;
    requested_stencil_ = prefer_stencil;
    has_stencil_ = depth_format != bgfx::TextureFormat::D32F;
    return true;
}

bgfx::TextureHandle SceneViewportTarget::Color() const
{
    return bgfx::isValid(framebuffer_) ? bgfx::getTexture(framebuffer_) : bgfx::TextureHandle BGFX_INVALID_HANDLE;
}
