#include "native_edit_session.h"
#include "scene_renderer.h"
#include "editor_imgui_renderer.h"
#include <algorithm>
#include <array>
#include <cstring>
#include <cmath>
#include <iostream>
#include <vector>

namespace
{
constexpr bgfx::ViewId panel_view = 4, copy_view = 5;
constexpr int panel_w = 640, panel_h = 400;
using Pixel = std::array<std::uint8_t, 4>;

bool RenderProjectImage(NativeEditSession& edit,int scene_w,int scene_h,bool linear_scene)
{
    SceneRenderer renderer;
    SceneViewportTarget scene, panel;
    if (!renderer.Initialize(edit.Project().geometry, false) || edit.Project().bricks.empty() ||
        edit.Project().bricks.front().id != "fate.door.basic" ||
        !renderer.SetDoorPose(PoseFromDoorHinge(edit.Project().bricks.front().position, false)) ||
        !panel.Resize(panel_w, panel_h)) return false;
    const auto color = renderer.SubmitViewport(scene, scene_w, scene_h);
    if (!bgfx::isValid(color)) return false;

    bgfx::setViewFrameBuffer(panel_view, panel.Framebuffer());
    bgfx::setViewClear(panel_view, BGFX_CLEAR_COLOR, 0x811c51ff);
    ImGui::CreateContext();
    EditorImguiRenderer gui;
    if (!gui.Initialize()) { ImGui::DestroyContext(); return false; }
    auto& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;
    io.DisplaySize = {panel_w, panel_h};
    const auto texture_id = EditorImguiRenderer::TextureId(color,linear_scene);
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

    const bool submitted = gui.Submit(*ImGui::GetDrawData(), panel_view, panel_w, panel_h);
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
    const int x0 = static_cast<int>(corner.x), y0 = static_cast<int>(corner.y);
    if (!read_ok || !docked || !submitted || x0 < 1 || y0 < 1 || x0 + scene_w > panel_w || y0 + scene_h > panel_h) return false;
    int differences = 0, presentation_changes = 0;
    for (int y = 0; y < scene_h; ++y)
        for (int x = 0; x < scene_w; ++x)
        {
            auto expected = a[y * scene_w + x];
            const auto actual = b[(y0 + y) * panel_w + x0 + x];
            if (linear_scene)
                for (std::size_t ch=0; ch<3; ++ch)
                {
                    const auto v = float(expected[ch])/255.F;
                    const auto srgb = v <= 0.0031308F ? v*12.92F : 1.055F*std::pow(v,1.F/2.4F)-0.055F;
                    expected[ch] = static_cast<std::uint8_t>(std::lround(255.F*srgb));
                }
            differences += actual != expected;
            presentation_changes += actual != a[y * scene_w + x];
        }
    const bool known_gap = a[scene_h / 2 * scene_w + scene_w / 2] == Pixel{38,52,69,255};
    std::cout << "Docked Fate texture " << scene_w << 'x' << scene_h << " at " << x0 << ',' << y0
              << "; transfer=" << linear_scene << ", errors=" << differences << ", encoded pixels="
              << presentation_changes << "; known gap=" << known_gap << '\n';
    const bool font_visible = std::any_of(b.begin(), b.begin() + y0 * panel_w, [](const Pixel& pixel) {
        return pixel[0] >= 200 && pixel[1] >= 200 && pixel[2] >= 200;
    });
    return differences == 0 && known_gap && font_visible &&
        (linear_scene ? presentation_changes > 300 : presentation_changes == 0);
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
    const auto ok = RenderProjectImage(*edit,143,91,false) && RenderProjectImage(*edit,143,91,true) &&
        RenderProjectImage(*edit,97,137,true);
    bgfx::resetView(SceneRenderer::viewport_view);
    bgfx::resetView(panel_view);
    bgfx::shutdown();
    return ok ? 0 : 3;
}
