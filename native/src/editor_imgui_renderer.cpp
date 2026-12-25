#include "editor_imgui_renderer.h"
#include "fs_editor_image.h"
#include "vs_editor_image.h"

#include <bx/math.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace
{
constexpr ImTextureID linear_scene_bit = ImTextureID{1} << 16;
constexpr ImTextureID handle_bits = linear_scene_bit - 1;
constexpr unsigned width_shift=17,height_shift=33;
constexpr ImTextureID allowed_bits=(ImTextureID{1}<<49)-1;
static_assert(sizeof(ImTextureID)>=sizeof(std::uint64_t));
}

ImTextureID EditorImguiRenderer::TextureId(bgfx::TextureHandle texture,bool linear_scene)
{
    return bgfx::isValid(texture) ?
        (static_cast<ImTextureID>(texture.idx) + 1) | (linear_scene ? linear_scene_bit : 0) : ImTextureID_Invalid;
}

ImTextureID EditorImguiRenderer::SupersampledSceneTextureId(bgfx::TextureHandle texture,
    std::uint16_t display_width,std::uint16_t display_height)
{
    if (!bgfx::isValid(texture) || !display_width || !display_height) return ImTextureID_Invalid;
    return TextureId(texture,true) | (ImTextureID{display_width}<<width_shift) |
        (ImTextureID{display_height}<<height_shift);
}

EditorImguiRenderer::~EditorImguiRenderer()
{
    if (bgfx::isValid(font_)) bgfx::destroy(font_);
    if (bgfx::isValid(sampler_)) bgfx::destroy(sampler_);
    if (bgfx::isValid(display_transfer_)) bgfx::destroy(display_transfer_);
    if (bgfx::isValid(program_)) bgfx::destroy(program_);
}

bool EditorImguiRenderer::Initialize()
{
    if (!ImGui::GetCurrentContext() || bgfx::isValid(program_)) return false;
    const auto vs = bgfx::createShader(bgfx::makeRef(vs_editor_image, sizeof(vs_editor_image)));
    const auto fs = bgfx::createShader(bgfx::makeRef(fs_editor_image, sizeof(fs_editor_image)));
    if (!bgfx::isValid(vs) || !bgfx::isValid(fs))
    {
        if (bgfx::isValid(vs)) bgfx::destroy(vs);
        if (bgfx::isValid(fs)) bgfx::destroy(fs);
        return false;
    }
    program_ = bgfx::createProgram(vs, fs, true);
    sampler_ = bgfx::createUniform("s_editorImage", bgfx::UniformType::Sampler);
    display_transfer_ = bgfx::createUniform("u_editorDisplayTransfer",bgfx::UniformType::Vec4);
    auto& io = ImGui::GetIO();
    unsigned char* pixels{};
    int w{}, h{};
    io.Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
    const auto limit = bgfx::getCaps()->limits.maxTextureSize;
    if (!pixels || w <= 0 || h <= 0 || static_cast<unsigned>(w) > limit || static_cast<unsigned>(h) > limit ||
        static_cast<std::uint64_t>(w) * h * 4 > UINT32_MAX ||
        !bgfx::isValid(program_) || !bgfx::isValid(sampler_) || !bgfx::isValid(display_transfer_)) return false;
    font_ = bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8,
        BGFX_TEXTURE_NONE, bgfx::copy(pixels, static_cast<std::uint32_t>(w * static_cast<std::uint64_t>(h) * 4)));
    if (!bgfx::isValid(font_)) return false;
    io.Fonts->SetTexID(TextureId(font_));
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
    layout_.begin().add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true).end();
    static_assert(sizeof(ImDrawVert) == 20 && sizeof(ImDrawIdx) == 2);
    return true;
}

bool EditorImguiRenderer::Submit(const ImDrawData& data, bgfx::ViewId view, std::uint16_t width, std::uint16_t height)
{
    if (!bgfx::isValid(font_) || !width || !height || data.DisplaySize.x <= 0 || data.DisplaySize.y <= 0) return false;
    const auto pos = data.DisplayPos;
    float projection[16];
    bx::mtxOrtho(projection, pos.x, pos.x + data.DisplaySize.x, pos.y + data.DisplaySize.y,
        pos.y, 0, 1, 0, bgfx::getCaps()->homogeneousDepth);
    bgfx::setViewRect(view, 0, 0, width, height);
    bgfx::setViewMode(view, bgfx::ViewMode::Sequential);
    bgfx::setViewTransform(view, nullptr, projection);
    bgfx::touch(view);
    for (const auto* list : data.CmdLists)
    {
        if (list->VtxBuffer.empty() || list->IdxBuffer.empty()) continue;
        bgfx::TransientVertexBuffer vb;
        bgfx::TransientIndexBuffer ib;
        if (!bgfx::allocTransientBuffers(&vb, layout_, list->VtxBuffer.Size, &ib, list->IdxBuffer.Size)) return false;
        std::memcpy(vb.data, list->VtxBuffer.Data, vb.size);
        std::memcpy(ib.data, list->IdxBuffer.Data, ib.size);
        for (const auto& cmd : list->CmdBuffer)
        {
            // The host does not register custom rendering callbacks.
            if (cmd.UserCallback || !cmd.ElemCount) continue;
            const auto tag = cmd.GetTexID();
            const auto id = tag & handle_bits;
            const auto resolved_w=(tag >> width_shift)&handle_bits;
            const auto resolved_h=(tag >> height_shift)&handle_bits;
            if (!id || (tag & ~allowed_bits) ||
                ((resolved_w!=0)!=(resolved_h!=0)) || (resolved_w && !(tag & linear_scene_bit)) ||
                cmd.VtxOffset >= static_cast<unsigned>(list->VtxBuffer.Size) ||
                cmd.IdxOffset > static_cast<unsigned>(list->IdxBuffer.Size) ||
                cmd.ElemCount > static_cast<unsigned>(list->IdxBuffer.Size) - cmd.IdxOffset) return false;
            const auto x = [&](float v) { return std::clamp((v - pos.x) * data.FramebufferScale.x, 0.0F, float(width)); };
            const auto y = [&](float v) { return std::clamp((v - pos.y) * data.FramebufferScale.y, 0.0F, float(height)); };
            const auto left = std::floor(x(cmd.ClipRect.x)), top = std::floor(y(cmd.ClipRect.y));
            const auto right = std::ceil(x(cmd.ClipRect.z)), bottom = std::ceil(y(cmd.ClipRect.w));
            if (!(right > left && bottom > top)) continue;
            bgfx::setScissor(left, top, right - left, bottom - top);
            bgfx::setVertexBuffer(0, &vb, cmd.VtxOffset, list->VtxBuffer.Size - cmd.VtxOffset);
            bgfx::setIndexBuffer(&ib, cmd.IdxOffset, cmd.ElemCount);
            const float transfer[]{(tag & linear_scene_bit) ? 1.F : 0.F,
                static_cast<float>(resolved_w),static_cast<float>(resolved_h),0.F};
            bgfx::setUniform(display_transfer_,transfer);
            bgfx::setTexture(0, sampler_, bgfx::TextureHandle{static_cast<std::uint16_t>(id - 1)},
                BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP | BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A |
                BGFX_STATE_BLEND_FUNC_SEPARATE(BGFX_STATE_BLEND_SRC_ALPHA, BGFX_STATE_BLEND_INV_SRC_ALPHA,
                    BGFX_STATE_BLEND_ONE, BGFX_STATE_BLEND_INV_SRC_ALPHA));
            bgfx::submit(view, program_);
        }
    }
    return true;
}
