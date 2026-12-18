#pragma once
#include "native_skinned_character.h"
#include "actor_outline_style.h"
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
    void SubmitOutline(bgfx::ViewId view,const std::array<float,3>& position,float yaw,
        int width,int height,const std::array<float,3>& light, const ActorOutlineStyle& style,
        const std::array<float,3>& eye,bool perspective) const;
    void Submit(bgfx::ViewId view, const std::array<float, 3>& position, float yaw,
        const std::array<float,3>& eye, const std::array<float,3>& forward, bool transparent, bool eye_detail, bool hair_detail, bool face_detail, bool perspective,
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
        bgfx::TextureHandle hair_texture = BGFX_INVALID_HANDLE;
        std::array<float,4> hair_band{};
        bgfx::TextureHandle face_texture = BGFX_INVALID_HANDLE;
        std::optional<CharacterFaceField> face_field;
        float outline_width_scale = 1.0F;
        std::optional<CharacterCameraCorrection> camera_correction;
    };
    void BindCameraCorrection(const Draw& draw,const float* model,const std::array<float,3>& eye,bool perspective) const;
    bgfx::UniformHandle camera_correction_ = BGFX_INVALID_HANDLE;
    const SkinnedCharacter* asset_{};
    std::vector<Draw> draws_;
    std::vector<CharacterMatrix> current_pose_;
    std::vector<bgfx::DynamicVertexBufferHandle> streams_;
    std::vector<bgfx::TextureHandle> images_;
    struct HairCutoutTexture
    {
        std::uint32_t image;
        std::uint8_t cutoff;
        bgfx::TextureHandle handle;
    };
    std::vector<HairCutoutTexture> hair_cutout_textures_;
    std::vector<bgfx::TextureHandle> mask_images_;
    bgfx::TextureHandle white_ = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle program_ = BGFX_INVALID_HANDLE;
    bgfx::ProgramHandle outline_program_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle outline_viewport_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle outline_light_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle outline_ink_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle sampler_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle options_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle hair_sampler_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle hair_band_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle view_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle face_sampler_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle face_field_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle face_right_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle face_forward_ = BGFX_INVALID_HANDLE;
};
