#include "scene_viewport_target.h"

#include <limits>
#include <initializer_list>

SceneViewportTarget::~SceneViewportTarget()
{
    if (bgfx::isValid(framebuffer_)) bgfx::destroy(framebuffer_);
}

bool SceneViewportTarget::Resize(std::uint32_t width, std::uint32_t height, bool prefer_stencil,unsigned samples)
{
    const auto* caps = bgfx::getCaps();
    if (samples!=1 && samples!=4) return false;
    constexpr auto msaa = BGFX_CAPS_FORMAT_TEXTURE_FRAMEBUFFER_MSAA;
    const std::uint64_t flags = samples == 4 ? BGFX_TEXTURE_RT_MSAA_X4 : BGFX_TEXTURE_RT;
    const auto limit = caps->limits.maxTextureSize;
    if (width == 0 || height == 0 || width > limit || height > limit ||
        width > std::numeric_limits<std::uint16_t>::max() ||
        height > std::numeric_limits<std::uint16_t>::max())
    {
        return false;
    }
    if (width == width_ && height == height_ && requested_stencil_ == prefer_stencil && samples_ == samples)
    {
        return true;
    }

    const auto w = static_cast<std::uint16_t>(width);
    const auto h = static_cast<std::uint16_t>(height);
    auto depth_format = bgfx::TextureFormat::D32F;
    if (prefer_stencil)
    {
        for (const auto format : {bgfx::TextureFormat::D32FS8,bgfx::TextureFormat::D24S8})
            if (bgfx::isTextureValid(0,false,1,format,flags) && (samples==1 || (caps->formats[format]&msaa)))
            {
                depth_format = format;
                break;
            }
    }
    if (samples==4 && (!(caps->formats[bgfx::TextureFormat::RGBA8]&msaa) ||
        !(caps->formats[depth_format]&msaa) || (prefer_stencil && depth_format==bgfx::TextureFormat::D32F)))
        return false;
    const bgfx::TextureHandle attachments[]{
        bgfx::createTexture2D(w,h,false,1,bgfx::TextureFormat::RGBA8,flags),
        bgfx::createTexture2D(w,h,false,1,depth_format,flags)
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
    samples_ = samples;
    has_stencil_ = depth_format != bgfx::TextureFormat::D32F;
    depth_format_=depth_format;
    return true;
}

bgfx::TextureHandle SceneViewportTarget::Color() const
{
    return bgfx::isValid(framebuffer_) ? bgfx::getTexture(framebuffer_) : bgfx::TextureHandle BGFX_INVALID_HANDLE;
}


bgfx::TextureHandle SceneViewportTarget::DepthAttachment() const
{
    return bgfx::isValid(framebuffer_) ? bgfx::getTexture(framebuffer_,1) : bgfx::TextureHandle BGFX_INVALID_HANDLE;
}
bgfx::TextureHandle SceneViewportTarget::SampledDepth() const
{
    if (!bgfx::isValid(framebuffer_) || samples_!=1) return BGFX_INVALID_HANDLE;
    // Matches the attachment selected by Resize. Stencil formats are not
    // exposed here: the occluder prepass does not require stencil.
    if (has_stencil_ ||
        !(bgfx::getCaps()->formats[bgfx::TextureFormat::D32F]&BGFX_CAPS_FORMAT_TEXTURE_2D))
        return BGFX_INVALID_HANDLE;
    return bgfx::getTexture(framebuffer_,1);
}
