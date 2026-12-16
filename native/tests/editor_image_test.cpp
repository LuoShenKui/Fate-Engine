#include "native_edit_session.h"
#include "scene_renderer.h"
#include "imgui.h"
#include "fs_editor_image.h"
#include "vs_editor_image.h"
#include <bx/math.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <vector>

namespace
{
constexpr bgfx::ViewId panel_view = 4, copy_view = 5;
constexpr int panel_w = 640, panel_h = 400;
using Pixel = std::array<std::uint8_t, 4>;

bool RenderProjectImage(NativeEditSession& edit, int scene_w, int scene_h)
{
    SceneRenderer renderer;
    SceneViewportTarget scene, panel;
    if (!renderer.Initialize(edit.Project().geometry, false) || edit.Project().bricks.empty() ||
        edit.Project().bricks.front().id != "fate.door.basic" ||
        !renderer.SetDoorPose(PoseFromDoorHinge(edit.Project().bricks.front().position, false)) ||
        !panel.Resize(panel_w, panel_h)) return false;
    const auto color = renderer.SubmitViewport(scene, scene_w, scene_h);
    if (!bgfx::isValid(color)) return false;

    const auto vs = bgfx::createShader(bgfx::makeRef(vs_editor_image, sizeof(vs_editor_image)));
    const auto fs = bgfx::createShader(bgfx::makeRef(fs_editor_image, sizeof(fs_editor_image)));
    if (!bgfx::isValid(vs) || !bgfx::isValid(fs))
    {
        if (bgfx::isValid(vs)) bgfx::destroy(vs);
        if (bgfx::isValid(fs)) bgfx::destroy(fs);
        return false;
    }
    const auto program = bgfx::createProgram(vs, fs, true);
    const auto sampler = bgfx::createUniform("s_editorImage", bgfx::UniformType::Sampler);
    if (!bgfx::isValid(program) || !bgfx::isValid(sampler))
    {
        if (bgfx::isValid(program)) bgfx::destroy(program);
        if (bgfx::isValid(sampler)) bgfx::destroy(sampler);
        return false;
    }
    bgfx::setViewFrameBuffer(panel_view, panel.Framebuffer());
    bgfx::setViewRect(panel_view, 0, 0, panel_w, panel_h);
    bgfx::setViewClear(panel_view, BGFX_CLEAR_COLOR, 0x811c51ff);
    bgfx::setViewMode(panel_view, bgfx::ViewMode::Sequential);
    float projection[16];
    bx::mtxOrtho(projection, 0, panel_w, panel_h, 0, 0, 1, 0, bgfx::getCaps()->homogeneousDepth);
    bgfx::setViewTransform(panel_view, nullptr, projection);

    ImGui::CreateContext();
    auto& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;
    io.DisplaySize = {panel_w, panel_h};
    unsigned char* font{};
    int font_width{}, font_height{};
    io.Fonts->GetTexDataAsRGBA32(&font, &font_width, &font_height);
    io.Fonts->SetTexID(0x10000);
    const ImTextureID texture_id = static_cast<ImTextureID>(color.idx) + 1;

    ImVec2 corner{};
    bool docked = false;
    for (int f = 0; f < 3; ++f)
    {
        ImGui::NewFrame();
        const auto dock_id = ImGui::DockSpaceOverViewport();
        ImGui::SetNextWindowDockID(dock_id, ImGuiCond_Once);
        ImGui::Begin("Fate Scene");
        ImGui::Image(ImTextureRef(texture_id), {static_cast<float>(scene_w), static_cast<float>(scene_h)});
        corner = ImGui::GetItemRectMin();
        docked = ImGui::IsWindowDocked();
        ImGui::End();
        ImGui::Render();
    }

    bgfx::VertexLayout layout;
    layout.begin().add(bgfx::Attrib::Position, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::TexCoord0, 2, bgfx::AttribType::Float)
        .add(bgfx::Attrib::Color0, 4, bgfx::AttribType::Uint8, true).end();
    static_assert(sizeof(ImDrawVert) == 20 && sizeof(ImDrawIdx) == 2);
    const auto* data = ImGui::GetDrawData();
    int images = 0;
    for (int i = 0; i < data->CmdListsCount; ++i)
    {
        const auto& list = *data->CmdLists[i];
        for (const auto& cmd : list.CmdBuffer)
        {
            if (cmd.GetTexID() != texture_id || cmd.ElemCount != 6) continue;
            bgfx::TransientVertexBuffer vb;
            bgfx::TransientIndexBuffer ib;
            if (!bgfx::allocTransientBuffers(&vb, layout, list.VtxBuffer.Size, &ib, list.IdxBuffer.Size)) continue;
            std::memcpy(vb.data, list.VtxBuffer.Data, sizeof(ImDrawVert) * list.VtxBuffer.Size);
            std::memcpy(ib.data, list.IdxBuffer.Data, sizeof(ImDrawIdx) * list.IdxBuffer.Size);
            bgfx::setTexture(0, sampler, color, BGFX_SAMPLER_U_CLAMP | BGFX_SAMPLER_V_CLAMP |
                BGFX_SAMPLER_MIN_POINT | BGFX_SAMPLER_MAG_POINT);
            bgfx::setVertexBuffer(0, &vb, cmd.VtxOffset, list.VtxBuffer.Size - cmd.VtxOffset);
            bgfx::setIndexBuffer(&ib, cmd.IdxOffset, cmd.ElemCount);
            bgfx::setState(BGFX_STATE_WRITE_RGB | BGFX_STATE_WRITE_A);
            bgfx::submit(panel_view, program);
            ++images;
        }
    }
    ImGui::DestroyContext();

    const auto stage = [](int w, int h) {
        return bgfx::createTexture2D(w, h, false, 1, bgfx::TextureFormat::RGBA8,
            BGFX_TEXTURE_BLIT_DST | BGFX_TEXTURE_READ_BACK);
    };
    const auto scene_read = stage(scene_w, scene_h), panel_read = stage(panel_w, panel_h);
    if (!bgfx::isValid(scene_read) || !bgfx::isValid(panel_read))
    {
        if (bgfx::isValid(scene_read)) bgfx::destroy(scene_read);
        if (bgfx::isValid(panel_read)) bgfx::destroy(panel_read);
        bgfx::destroy(sampler);
        bgfx::destroy(program);
        return false;
    }
    bgfx::blit(copy_view, {.handle = scene_read}, {.handle = color});
    bgfx::blit(copy_view, {.handle = panel_read}, {.handle = panel.Color()});
    bgfx::frame();
    std::vector<Pixel> a(scene_w * scene_h), b(panel_w * panel_h);
    const auto ra = bgfx::read({.handle = scene_read}, a.data());
    const auto rb = bgfx::read({.handle = panel_read}, b.data());
    const bool read_ok = ra != UINT32_MAX && rb != UINT32_MAX;
    const auto ready = std::max(ra == UINT32_MAX ? 0U : ra, rb == UINT32_MAX ? 0U : rb);
    while (bgfx::frame() < ready) {}
    bgfx::destroy(scene_read);
    bgfx::destroy(panel_read);
    bgfx::destroy(sampler);
    bgfx::destroy(program);
    const int x0 = static_cast<int>(corner.x), y0 = static_cast<int>(corner.y);
    if (!read_ok || !docked || images != 1 || x0 < 1 || y0 < 1 || x0 + scene_w > panel_w || y0 + scene_h > panel_h) return false;
    int differences = 0;
    for (int y = 0; y < scene_h; ++y)
        for (int x = 0; x < scene_w; ++x)
            differences += a[y * scene_w + x] != b[(y0 + y) * panel_w + x0 + x];
    const bool known_gap = a[scene_h / 2 * scene_w + scene_w / 2] == Pixel{38,52,69,255};
    std::cout << "Docked Fate texture " << scene_w << 'x' << scene_h << " at " << x0 << ',' << y0
              << "; pixel differences=" << differences << "; known gap=" << known_gap << '\n';
    return differences == 0 && known_gap && b.front() == Pixel{129,28,81,255};
}
}

int main(int argc, char** argv)
{
    std::string err;
    auto edit = argc == 2 ? NativeEditSession::Open(argv[1], err) : std::nullopt;
    if (!edit) { std::cerr << err << '\n'; return 1; }
    bgfx::Init init;
    init.type = bgfx::RendererType::Vulkan;
    init.swapChain.width = init.swapChain.height = 0;
    if (!bgfx::init(init)) return 2;
    const auto ok = RenderProjectImage(*edit, 143, 91) && RenderProjectImage(*edit, 97, 137);
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::resetView(panel_view);
    bgfx::shutdown();
    return ok ? 0 : 3;
}
