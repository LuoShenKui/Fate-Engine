#pragma once

#include <bgfx/bgfx.h>
#include <imgui.h>
#include <cstdint>

class EditorImguiRenderer
{
public:
    EditorImguiRenderer() = default;
    EditorImguiRenderer(const EditorImguiRenderer&) = delete;
    EditorImguiRenderer& operator=(const EditorImguiRenderer&) = delete;
    ~EditorImguiRenderer();

    // Use a dedicated ImGui context. Release before bgfx shutdown.
    bool Initialize();
    bool Submit(const ImDrawData& data, bgfx::ViewId view, std::uint16_t width, std::uint16_t height);
    static ImTextureID TextureId(bgfx::TextureHandle texture,bool linear_scene = false);
    // The scene texture has two full-resolution raster samples per axis.
    static ImTextureID SupersampledSceneTextureId(bgfx::TextureHandle texture,
        std::uint16_t display_width,std::uint16_t display_height);
private:
    bgfx::ProgramHandle program_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle sampler_ = BGFX_INVALID_HANDLE;
    bgfx::UniformHandle display_transfer_ = BGFX_INVALID_HANDLE;
    bgfx::TextureHandle font_ = BGFX_INVALID_HANDLE;
    bgfx::VertexLayout layout_;
};
