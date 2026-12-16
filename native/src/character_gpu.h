#pragma once
#include "native_skinned_character.h"
#include <bgfx/bgfx.h>
#include <functional>

class CharacterGpu
{
public:
    CharacterGpu() = default;
    ~CharacterGpu();
    CharacterGpu(const CharacterGpu&) = delete;
    CharacterGpu& operator=(const CharacterGpu&) = delete;

    bool Initialize(const SkinnedCharacter& asset);
    bool Update(std::span<const CharacterMatrix> world);
    void Submit(bgfx::ViewId view, const std::array<float, 3>& position, float yaw,
        const std::array<float,3>& eye, const std::array<float,3>& forward, bool transparent, bool details,
        const std::function<void(const float*,const char*,const char*)>& bind_ramp) const;

private:
    struct Draw
    {
        std::uint32_t stream, count;
        bgfx::IndexBufferHandle index;
        bgfx::TextureHandle texture;
        std::array<float, 4> color;
        float cutoff;
        std::uint32_t sampler_flags;
        bool transparent;
        std::size_t primitive;
        std::array<float,3> center{};
        std::string semantic;
        std::string region;
        float eye_catchlight{};
    };
    const SkinnedCharacter* asset_{};
    std::vector<Draw> draws_;
    std::vector<bgfx::DynamicVertexBufferHandle> streams_;
    std::vector<bgfx::TextureHandle> images_;
    bgfx::TextureHandle white_ = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle program_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle sampler_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle options_ = BGFX_INVALID_HANDLE;
};
