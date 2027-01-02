#pragma once

#include <bgfx/bgfx.h>

#include <cstdint>
#include <utility>

// Framebuffer owned by the scene viewport, not by the window or UI. The owner
// must release it before bgfx shutdown. The returned texture is borrowed and
// must be queried again after a successful resize.
class SceneViewportTarget
{
public:
    SceneViewportTarget() = default;
    ~SceneViewportTarget();
    SceneViewportTarget(const SceneViewportTarget&) = delete;
    SceneViewportTarget& operator=(const SceneViewportTarget&) = delete;

    // Transfer an already completed target without recreating attachments.
    // No queued producer/readback may still borrow either target.
    void Swap(SceneViewportTarget& other) noexcept {
        using std::swap;
        swap(framebuffer_,other.framebuffer_);swap(width_,other.width_);swap(height_,other.height_);
        swap(requested_stencil_,other.requested_stencil_);swap(has_stencil_,other.has_stencil_);
        swap(samples_,other.samples_);swap(depth_format_,other.depth_format_);
    }
    bool Resize(std::uint32_t width, std::uint32_t height, bool prefer_stencil = false,unsigned samples = 1);
    bool HasStencil() const { return has_stencil_; }
    bgfx::FrameBufferHandle Framebuffer() const { return framebuffer_; }
    bgfx::TextureHandle Color() const;
    // Actual second framebuffer attachment, including non-sampled stencil
    // targets. For ownership/format inspection only; not a sampling license.
    bgfx::TextureHandle DepthAttachment() const;
    bgfx::TextureFormat::Enum ColorFormat() const {return bgfx::TextureFormat::RGBA8;}
    bgfx::TextureFormat::Enum DepthFormat() const {return depth_format_;}
    unsigned Samples() const {return samples_;}
    // Borrowed non-MSAA depth for a later view's occlusion test. Never sample
    // the attachment from a view currently writing this framebuffer.
    bgfx::TextureHandle SampledDepth() const;
    std::uint16_t Width() const { return width_; }
    std::uint16_t Height() const { return height_; }

private:
    bgfx::FrameBufferHandle framebuffer_ = BGFX_INVALID_HANDLE;
    std::uint16_t width_ = 0;
    std::uint16_t height_ = 0;
    bool requested_stencil_ = false;
    bool has_stencil_ = false;
    unsigned samples_ = 1;
    bgfx::TextureFormat::Enum depth_format_=bgfx::TextureFormat::D32F;
};
